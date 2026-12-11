Scriptname SNBaka_SlaveTatsModule
; REV-72 SlaveTats module (recordless observer/detection class ? module contract point 3,
; fomod.md ?architecture). NO SexLab/OStim/etc types here; the only foreign API surface is
; SlaveTats itself (compile-stubbed in tools\compile\local; runtime resolved from whichever
; SlaveTats install wins MO2 priority ? currently SlaveTatsNG 0.8.2, a strict superset of
; legacy SE per the REV-72 research, so this module's calls are safe under either).

; ------------------------------------------------------------------
; STATE (StorageUtil, "SNBaka.ST." prefix; player-keyed)
; ------------------------------------------------------------------
;   SNBaka.ST.Enabled        Int   1 = module active (default 1)
;   SNBaka.ST.ApplyOnSpank   Int   apply chosen set when spank heat rises (default 1)
;   SNBaka.ST.ApplyOnDefeat  Int   apply chosen set on defeat/downed (default 1)
;   SNBaka.ST.ApplyOnEscalation Int apply chosen set at escalation handoff (default 0)
;   SNBaka.ST.SpankSetSection / .SpankSetName   String  user-chosen degradation set (spank)
;   SNBaka.ST.DefeatSetSection / .DefeatSetName String  (defeat)
;   SNBaka.ST.EscalationSetSection / .EscalationSetName String (escalation)
;   SNBaka.ST.RefreshCount  Int   times RefreshPacks was invoked (diagnostic counter)
;   SNBaka.ST.SectionCount  Int   sections found in the last discovery pass (diagnostic)
;   SNBaka.ST.DiscoveredAt  Float game-time stamp of the last discovery pass
;   SNBaka.ST.Applied       StringList (actor-keyed) applied entries this module owns
;   REV-150 v3 entry format: "section|name|color|mode|area|timestamp"
;     (timestamp = real-time seconds, Utility.GetCurrentRealTime(); mode = the
;     application origin - spank/defeat/escalation/picker/llm_action/downedmenu/
;     event/forced; area = the SlaveTats area the mark lives on, resolved from
;     the cache at apply time - Body/Face/Hands/Feet). REV-72 "section|name" and
;     REV-74 "section|name|color" entries remain readable: fields parse
;     positionally, absent fields default (mode=event, area="", timestamp=0 ->
;     freshness band "unknown"); _DropAppliedEntry is field-count agnostic
;     (prefix match), so old and new entries remove identically.
;   SNBaka.ST.Observe       Int   REV-156: master gate of the AMBIENT
;     EXPOSURE PASS (folded from the retired v1 ObservationPass; default 1)
;   SNBaka.ST.AmbientPct    Int   fire chance per daemon tick, percent
;     (default 35; MCM slider "Ambient Exposure Chance")
;   SNBaka.ST.AmbientFloor  Float per-actor exposure cooldown, real-time
;     seconds (default 600.0; surfaced at the gate report)
;   SNBaka.ST.AmbientLast   Float (actor-keyed) last ambient exposure
;     fire stamp, real-time seconds (the muse-floor pattern)
;   SNBaka.ST.AmbientNarr   Int   optional direct-narration second surface
;     for the ambient cue (default 0 = OFF; MCM "Tattoo Ambient Narration")
; ------------------------------------------------------------------

Bool Function Installed() Global
    ; Framework presence = the SlaveTats quest record loads from the esp (legacy SE esp, or
    ; the NG overwrite ? NG's runtime SlaveTats.pex shadows SE's by MO2 priority, but both
    ; installs carry SlaveTats.esp; the record resolves either way).
    ; REV-159 F-3 (S181 finding): cached ABSENCE -- the uncached probe logged a hard
    ; Papyrus error on every caller (arm pass + the new 30s ambient cadence) when the
    ; esp is absent. esp load state cannot change within a session; the flag is set
    ; once on first failed probe and short-circuits every later call.
    ; S316 fix: the absence used to be cached in StorageUtil on the None key, which rides the
    ; SAVE - a game first run without the mod never detected it after the mod was installed.
    ; The SKSE load-order lookup below is error-free when the plugin is absent, so no cache.
    If Game.GetModByName("SlaveTats.esp") == 255 && Game.GetLightModByName("SlaveTats.esp") == 65535
        Return False
    EndIf
    Return Game.GetFormFromFile(0x800, "SlaveTats.esp") != None
EndFunction

; SlaveTatsNG detection (REV-72 research 1d): NG's runtime SlaveTats.VERSION() returns
; SlaveTatsNG.VERSION() (e.g. "0.8.2"); legacy SE returns "1.0.0" (data-structure version).
; Rather than parsing version strings, probe the NG SKSE plugin directly (zero => absent).
Bool Function NGDetected() Global
    Return SKSE.GetPluginVersion("SlaveTatsNG") > 0
EndFunction

; ------------------------------------------------------------------
; DISCOVERY (REV-72 research 1a/1c)
; ------------------------------------------------------------------
; SlaveTats discovers packs purely from the filesystem: compile_cache() JContainers-scans
; Data\Textures\Actors\Character\slavetats\*.json into the JDB cache at .SlaveTats.cache.
; Under MO2, a DISABLED pack is entirely absent from the virtual Data tree ? so the
; discovered list reflects MO2-ENABLED packs only. Enabling a pack in MO2 (with MO2 closed
; or before launch) + Refresh in the MCM picks it up WITHOUT a game restart.
; ------------------------------------------------------------------

; Rebuild the SlaveTats cache from disk. Picks up newly MO2-enabled packs mid-session.
; compile_cache() pools everything it allocates and stores the result in the JDB global;
; release_cache() drops the old in-memory copy first so no stale entries linger.
Function RefreshPacks() Global
    If !Installed()
        Return
    EndIf
    SlaveTats.release_cache()
    Int cache = SlaveTats.compile_cache()
    Actor p = Game.GetPlayer()
    StorageUtil.SetIntValue(p, "SNBaka.ST.RefreshCount", StorageUtil.GetIntValue(p, "SNBaka.ST.RefreshCount", 0) + 1)
    If cache != 0
        Int sectionCount = _EnumerateSections(cache)
        StorageUtil.SetIntValue(p, "SNBaka.ST.SectionCount", sectionCount)
        StorageUtil.SetFloatValue(p, "SNBaka.ST.DiscoveredAt", Utility.GetCurrentGameTime())
        Debug.Trace("[SNBaka.ST] RefreshPacks: rebuilt cache ? " + sectionCount + " sections discovered")
    Else
        Debug.Trace("[SNBaka.ST] RefreshPacks: compile_cache() returned 0 ? no packs visible (are any enabled in MO2?)")
    EndIf
EndFunction

; Walk cache -> domain "default" -> areas -> sections; return the number of sections.
; Read-only on the framework-owned cache; retains nothing.
Int Function _EnumerateSections(Int cache) Global
    If cache == 0
        Return 0
    EndIf
    Int dom = JMap.getObj(cache, "default")
    If dom == 0
        Return 0
    EndIf
    String[] areas = JMap.allKeysPArray(dom)
    Int n = 0
    Int i = 0
    While i < areas.Length
        Int area = JMap.getObj(dom, areas[i])
        If area != 0
            n += JMap.count(area)
        EndIf
        i += 1
    EndWhile
    Return n
EndFunction

; ------------------------------------------------------------------
; APPLY / REMOVE (Baka's exact call convention: cf. ApplySpankMark L9143)
; ------------------------------------------------------------------

; ------------------------------------------------------------------
; REV-150.1 (2026-10-24) ? MALE-CURATION SCREEN (user ruling of record,
; slavetats.md REV-150.1). SlaveTats application is gender-agnostic; the
; REV-150 3.4 [malebody] refuse-all model flips to a WHITELIST:
;   (1) all "Gay - *" and "Femboy" sections auto-whitelist (the
;       Slavetats-GayMisc pack class ? male-authored by construction);
;   (2) every other pack passes a female-anatomy keyword denylist
;       screened on section+name (wording-only screen; the UV-alignment
;       risk for female-UV packs that pass ? SSS especially ? is
;       ACCEPTED, dogfood-and-drop per section, no re-ruling needed).
; The screen is pack-agnostic (new installs need no code change); the
; denylist is additive at the user's pen. EVERY module avenue funnels
; through ApplyTattoo, so gating THERE covers spank/defeat/escalation
; sets, the picker, LLM actions, and the forced-tattoo service alike.
; ------------------------------------------------------------------

; ASCII lowercase (Papyrus has no ToLower; SKSE StringUtil AsOrd/AsChar loop).
String Function _ToLower(String asText) Global
    ; S316: native (SNBakaUI.ToLowerAscii); the Papyrus loop below is unreachable fallback text kept for reference.
    If asText != ""
        Return DeDService.ToLowerAscii(asText)
    EndIf
    Int n = StringUtil.GetLength(asText)
    String result = ""
    Int i = 0
    While i < n
        Int c = StringUtil.AsOrd(StringUtil.GetNthChar(asText, i))
        If c >= 65 && c <= 90    ; A-Z
            c += 32
        EndIf
        result += StringUtil.AsChar(c)
        i += 1
    EndWhile
    Return result
EndFunction

; The female-anatomy keyword denylist (REV-150.1 ruling wording: pussy/
; vagina/cunt/clit/labia/breast/boob/tit/titty/nipple/womb/cervix/milf).
; True = hit = refuse the male apply. Additive at the user's pen: new
; words = one more ElseIf on the lowered text (ruling: wording-only).
Bool Function _HitsFemaleAnatomyKeywords(String asSection, String asName) Global
    String t = _ToLower(asSection + " " + asName)
    If StringUtil.Find(t, "pussy") >= 0
        Return True
    ElseIf StringUtil.Find(t, "vagina") >= 0
        Return True
    ElseIf StringUtil.Find(t, "cunt") >= 0
        Return True
    ElseIf StringUtil.Find(t, "clit") >= 0
        Return True
    ElseIf StringUtil.Find(t, "labia") >= 0
        Return True
    ElseIf StringUtil.Find(t, "breast") >= 0
        Return True
    ElseIf StringUtil.Find(t, "boob") >= 0
        Return True
    ElseIf StringUtil.Find(t, "nipple") >= 0
        Return True
    ElseIf StringUtil.Find(t, "womb") >= 0
        Return True
    ElseIf StringUtil.Find(t, "cervix") >= 0
        Return True
    ElseIf StringUtil.Find(t, "milf") >= 0
        Return True
    ElseIf StringUtil.Find(t, "titty") >= 0
        Return True
    EndIf
    ; "tit" hits EXCEPT the "tither"-class false positive.
    Int idx = StringUtil.Find(t, "tit")
    If idx >= 0 && StringUtil.Substring(t, idx + 3, 3) != "her"
        Return True
    EndIf
    Return False
EndFunction

; The whitelist verdict for one section/name pair: (1) the GayMisc class
; auto-whitelists; (2) everything else rides the keyword screen.
Bool Function MaleMayWear(String asSection, String asName) Global
    ; S316: the same screen in native code (SNBakaUI.STMaleMayWear, identical word list and the "tither" rule).
    Return DeDService.STMaleMayWear(asSection, asName)
    String sec = _ToLower(asSection)
    If StringUtil.Find(sec, "gay - ") == 0 || sec == "femboy"
        Return True
    EndIf
    Return !_HitsFemaleAnatomyKeywords(asSection, asName)
EndFunction

; Female-body class test for the module gate. Mirrors the motherboard's
; HasFemaleBody exactly (LeveledActorBase sex, editor-base fallback,
; sex 1 = female) so the two layers never disagree on the same actor.
Bool Function _IsFemaleClass(Actor akTarget) Global
    If !akTarget
        Return False
    EndIf
    ActorBase bse = akTarget.GetLeveledActorBase()
    If !bse
        bse = akTarget.GetActorBase()
    EndIf
    If !bse
        Return False
    EndIf
    Return bse.GetSex() == 1
EndFunction

; Apply one tattoo entry. Returns true if SlaveTats accepted the call.
; REV-74: aiColor < 0 = "not chosen" -> the module-wide default color (SNBaka.ST.DefaultColor,
; itself 0 = pack default / no recolor); aiColor 0 = pack default (explicit). The color is a
; 0xRRGGBB int; hex strings from the picker are parsed by _HexToInt.
Bool Function ApplyTattoo(Actor akTarget, String asSection, String asName, Int aiColor = -1, Bool abSilent = True, String asMode = "event") Global
    If !akTarget || !Installed()
        Return False
    EndIf
    ; REV-150.1 male-curation gate ? THE choke point for every module avenue
    ; (spank/defeat/escalation sets, picker, LLM actions, forced service).
    ; Female-class targets pass ungated; male-class targets must pass the
    ; whitelist screen (Gay - */Femboy auto-whitelist, else keyword denylist
    ; on section+name). Refusals are reason-coded, no cue fired.
    If !_IsFemaleClass(akTarget) && !MaleMayWear(asSection, asName)
        Debug.Trace("[SNBaka.ST] ApplyTattoo: REFUSED [male-not-curated] - '" + asName + "' (" + asSection + ") fails the REV-150.1 male whitelist on " + akTarget.GetDisplayName())
        Return False
    EndIf
    If aiColor < 0
        aiColor = StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.DefaultColor", 0)
    EndIf
    Bool ok = SlaveTats.simple_add_tattoo(akTarget, asSection, asName, aiColor, True, abSilent, 1.0)
    If ok
        ; REV-150 4.2: the v3 entry carries mode + area (cache-resolved) + the
        ; real-time apply stamp (the cum 0175 freshness-band precedent).
        StorageUtil.StringListAdd(akTarget, "SNBaka.ST.Applied", \
            asSection + "|" + asName + "|" + aiColor + "|" + asMode + "|" + _ResolveAreaFor(asSection, asName) + "|" + Utility.GetCurrentRealTime(), True)
        Debug.Trace("[SNBaka.ST] ApplyTattoo: applied '" + asName + "' (" + asSection + ") color=0x" + _IntToHex(aiColor) + " mode=" + asMode + " to " + akTarget.GetDisplayName())
        _QueueDescription(asSection, asName, asMode)   ; S327 (D-T8)
        _AutoDescribe(asSection, asName)   ; S329 (D-T10)
        _FireEvent(True, akTarget, asSection, asName, aiColor, asMode)
    Else
        ; Failure logging (rider Task 2): SlaveTats rejected the call ? the cache walk says
        ; the section/name pair exists, so a False here means the overlay add itself failed
        ; (missing texture files in the pack json is the usual cause). Surface it, don't swallow.
        Debug.Trace("[SNBaka.ST] ApplyTattoo: FAILED ? SlaveTats rejected '" + asName + "' (" + asSection + ") on " + akTarget.GetDisplayName() + " (pack json missing entries?)")
    EndIf
    Return ok
EndFunction

; Remove one tattoo entry. REV-74: fires sdb_tattoo_removed on success (rider 2: EVERY removal
; path fires, picker/ambient/LLM action alike).
Bool Function RemoveTattoo(Actor akTarget, String asSection, String asName, Bool abSilent = True, String asMode = "event") Global
    If !akTarget || !Installed()
        Return False
    EndIf
    Bool ok = SlaveTats.simple_remove_tattoo(akTarget, asSection, asName, True, abSilent)
    If ok
        _DropAppliedEntry(akTarget, asSection, asName)
        Debug.Trace("[SNBaka.ST] RemoveTattoo: removed '" + asName + "' (" + asSection + ") from " + akTarget.GetDisplayName() + " mode=" + asMode)
        _FireEvent(False, akTarget, asSection, asName, 0, asMode)
    Else
        Debug.Trace("[SNBaka.ST] RemoveTattoo: FAILED ? SlaveTats rejected '" + asName + "' (" + asSection + ") on " + akTarget.GetDisplayName())
    EndIf
    Return ok
EndFunction

; REV-74: applied-list entry now carries the color: "section|name|color" (old "section|name"
; entries from REV-72 saves remain readable ? the color field simply parses as absent/0).
String Function sectionColorEntry(String asSection, String asName, Int aiColor) Global
    Return asSection + "|" + asName + "|" + aiColor
EndFunction

; REV-74: drop one section|name pair from the applied bookkeeping (color-insensitive).
Function _DropAppliedEntry(Actor akTarget, String asSection, String asName) Global
    Int cnt = StorageUtil.StringListCount(akTarget, "SNBaka.ST.Applied")
    Int i = cnt
    While i > 0
        i -= 1
        String entry = StorageUtil.StringListGet(akTarget, "SNBaka.ST.Applied", i)
        If entry == asSection + "|" + asName || StringUtil.Find(entry, asSection + "|" + asName + "|") == 0
            StorageUtil.StringListRemoveAt(akTarget, "SNBaka.ST.Applied", i)
            Return
        EndIf
    EndWhile
EndFunction

; REV-74 (rider 2): application-event triggers ? fired from EVERY application path with the
; full payload the rider specifies (actor, section, name, location data, color, mode).
; Sentinel per fire is the REV-65 full-payload pattern: the event text itself carries the
; payload so the YAML cue can react to the SPECIFIC mark ({{ target }} etc. do the rest).
; REV-82 (?7 approved, ruling 3c): base text is OBSERVABLE-ONLY ("a fresh mark on their
; skin" ? the ?7 payload-reachability finding: response.content templates only player_name /
; event_json / time_desc / location / gameTimeStr and our 4-arg RegisterEvent fires no
; extraData, so section/name is NOT templateable in the YAML layer; the specific mark rides
; in THIS event text and the YAML points the LLM at it). The applied event appends an
; arousal-tier clause read on the MARKED ACTOR's own arousal (self-keyed ruling of record);
; neutral = SILENCE (base text alone, no invented state). The removed event ships base text
; only ? the approved clause wording is application-reaction text; removal tiers are a v2
; item unless re-ruled.
Function _FireEvent(Bool abApplied, Actor akTarget, String asSection, String asName, Int aiColor, String asMode) Global
    If !akTarget
        Return
    EndIf
    ; REV-185: spank-pack marks are EVENT MAKEUP - their narration lives
    ; on the spank event's own trigger (sdb_spanked), never on the
    ; immediate tattoo cues. Silent-skip (sentinel'd) for the blacklisted
    ; sections; everything else keeps the full REV-74 rider-2 payload.
    If !_IsBakaPack(asSection) && StyleOf(asSection) == "makeup"
        ; S316 makeup lanes: makeup is never narrated as a tattoo; it has its own events (placeholder
        ; text, register entry 60).
        String mk = DescriptionOf(asSection, asName)   ; S326: the description (custom > auto > 'name' (pack))
        If abApplied
            SkyrimNetApi.RegisterEvent("sdb_makeup_applied", akTarget.GetDisplayName() + " now wears fresh makeup (" + mk + "), just put on. Anyone who sees it reacts to the look.", akTarget, akTarget)
        Else
            SkyrimNetApi.RegisterEvent("sdb_makeup_removed", "The makeup on " + akTarget.GetDisplayName() + "'s face (" + mk + ") has been wiped away.", akTarget, akTarget)
        EndIf
        Debug.Trace("[SNBaka.ST] _FireEvent: makeup event (applied=" + abApplied + ") mode=" + asMode)
        Return
    EndIf
    If _SectionIsSpankMakeup(asSection)
        Debug.Trace("[SNBaka.ST] _FireEvent: SILENT-SKIP spank-makeup '" + asName + "' (" + asSection + ") on " + akTarget.GetDisplayName() + " - reserved to the spank trigger, not the tattoo cues -- REV-185")
        Return
    EndIf
    String mark = DescriptionOf(asSection, asName)   ; S326: the description (custom > auto > 'name' (pack))
    String evName = "sdb_tattoo_removed"
    String evText = "The mark on " + akTarget.GetDisplayName() + "'s skin (" + mark + ") has been wiped away."
    If abApplied && asMode == "bound"
        ; S448d: tattooed by force while their arms were bound (draft, register 138)
        evName = "sdb_tattoo_forced_bound"
        evText = Game.GetPlayer().GetDisplayName() + " has tattooed " + akTarget.GetDisplayName() + " by force: with " + akTarget.GetDisplayName() \
            + "'s arms locked in restraints, they could not push " + Game.GetPlayer().GetDisplayName() + " away or stop the needle. " \
            + akTarget.GetDisplayName() + " now wears a fresh mark they never agreed to (" + mark + "). Anyone who sees it reacts to the mark and to how it got there." + _ArousalClause(akTarget)
        Debug.Trace("[SNBaka.ST] S448d forced-bound tattoo event for " + akTarget.GetDisplayName())
    ElseIf abApplied
        evName = "sdb_tattoo_applied"
        evText = akTarget.GetDisplayName() + " now wears a fresh mark on their skin (" + mark + "), freshly applied. Anyone who sees it reacts to the specific mark." + _ArousalClause(akTarget)
    EndIf
    SkyrimNetApi.RegisterEvent(evName, evText, akTarget, akTarget)
    ; Mode + color ride in the log for dogfood; the LLM cue stays source-agnostic (?7).
    Debug.Trace("[SNBaka.ST] _FireEvent: " + evName + " mode=" + asMode + " color=0x" + _IntToHex(aiColor))
EndFunction

; REV-82 (?7, Draft C approved): arousal tier for the applied-event clause, read on the
; MARKED ACTOR's own arousal (self-keyed interpretation of record ? cumflation's matrix
; already conforms). Primary: OSL Aroused Reborn pure read via its SKSE plugin
; (GetArousal has time-update side effects ? NEVER at fire time; the plugin-version gate
; keeps us off the native binding when the DLL is absent). Fallback: SLO Aroused NG via
; the "sla_Framework" quest (both NG and Reborn ship that quest/script pair; Reborn is
; caught by the primary, NG only by this). Neither readable -> "" (neutral = SILENCE,
; no invented state). Thresholds per the D&D Features Planner: >=75 / 25?75 / <=25.
; Clause wording standard OF RECORD (ratified ?7, REV-82): OBSERVABLE BEHAVIOR ONLY ?
; describe what shows, never assert an internal state. This standard generalizes to
; every planner matrix implementation.
String Function _ArousalClause(Actor akTarget) Global
    Float arousal = -1.0
    If SKSE.GetPluginVersion("OSLAroused") > 0
        arousal = OSLArousedNative.GetArousalNoSideEffects(akTarget)
    Else
        If Quest.GetQuest("sla_Framework")    ; S420: untyped check, the type lives in the bridge
            arousal = SNBaka_ArousalBridge.SLArousal(akTarget) as Float
        EndIf
    EndIf
    If arousal < 0.0
        Return ""
    EndIf
    If arousal >= 75.0
        Return " Their own reaction betrays them: skin flushing, breath quickening, a heat in their eyes that the fresh ink has stoked rather than shamed."
    ElseIf arousal > 25.0
        Return " Their own reaction is unsettled: a held breath, a glance down at the fresh ink, fascination and scandal warring plainly on their face."
    Else
        Return " Their own reaction is raw: a strangled sound, hands pressing over the mark, horror and disgust plain for anyone to see."
    EndIf
EndFunction

; REV-74: 0xRRGGBB int <-> "rrggbb" hex string for the picker payload.
Int Function _HexToInt(String asHex) Global
    Int v = 0
    Int i = 0
    While i < StringUtil.GetLength(asHex) && i < 6
        String c = StringUtil.GetNthChar(asHex, i)
        Int d = StringUtil.Find("0123456789abcdef", c)
        If d < 0
            d = StringUtil.Find("0123456789ABCDEF", c)
        EndIf
        If d < 0
            d = 0
        EndIf
        v = v * 16 + d
        i += 1
    EndWhile
    Return v
EndFunction

String Function _IntToHex(Int aiColor) Global
    String hex = ""
    Int v = aiColor
    If v < 0
        v = 0
    EndIf
    Int divisor = 1048576    ; 16^5
    While divisor > 0
        Int d = (v / divisor) % 16
        hex += StringUtil.GetNthChar("0123456789abcdef", d)
        divisor = divisor / 16
    EndWhile
    Return hex
EndFunction

; Remove every entry the module applied to this actor (own bookkeeping list; never touches
; the framework's "SkyrimNet Spank" section entries applied by Baka's spank system).
; REV-74: entries are "section|name|color" (legacy REV-72 entries "section|name"); each
; removal fires sdb_tattoo_removed via RemoveTattoo. asMode labels the calling surface.
Function RemoveAllFromActor(Actor akTarget, String asMode = "bulk") Global
    If !akTarget
        Return
    EndIf
    Int cnt = StorageUtil.StringListCount(akTarget, "SNBaka.ST.Applied")
    Int i = cnt
    While i > 0
        i -= 1
        String entry = StorageUtil.StringListGet(akTarget, "SNBaka.ST.Applied", i)
        String sec = ""
        String nm = ""
        Int sep = StringUtil.Find(entry, "|")
        If sep > 0
            sec = StringUtil.Substring(entry, 0, sep)
            String rest = StringUtil.Substring(entry, sep + 1)
            Int sep2 = StringUtil.Find(rest, "|")
            If sep2 >= 0
                nm = StringUtil.Substring(rest, 0, sep2)    ; strip the trailing color field
            Else
                nm = rest                                    ; legacy REV-72 entry
            EndIf
        EndIf
        If sec != "" && nm != ""
            RemoveTattoo(akTarget, sec, nm, True, asMode)
        EndIf
    EndWhile
    StorageUtil.StringListClear(akTarget, "SNBaka.ST.Applied")
EndFunction

; ------------------------------------------------------------------
; EVENT HOOKS (motherboard-called; per-event toggles gate them)
; ------------------------------------------------------------------
; These EXTEND Baka's spank-mark system (approved 2b design): the existing "SkyrimNet
; Spank" heat-stage marks are untouched; a user-chosen set from a discovered pack is
; applied ALONGSIDE when the event fires and the toggle is on.
; ------------------------------------------------------------------

; Spank-heat event: called from ApplySpankMark after Baka's own marks.
Function OnSpankHeat(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    If !akTarget || StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1
        Return
    EndIf
    If StorageUtil.GetIntValue(p, "SNBaka.ST.ApplyOnSpank", 1) != 1
        Return
    EndIf
    String section = StorageUtil.GetStringValue(p, "SNBaka.ST.SpankSetSection", "")
    String name = StorageUtil.GetStringValue(p, "SNBaka.ST.SpankSetName", "")
    If section == "" || name == ""
        ; [REV-184 D5] FRESH-DEFAULT: no set chosen yet -> default to OUR
        ; shipped spank set ("SkyrimNet Spank" / "spank_ass", the shipped
        ; skyrimnet_spank.json pack) instead of idling. Saved values are
        ; untouched (existing saves keep their pick -- fresh-default-vs-saved
        ; migration note of record); the MCM picker still overrides this.
        section = "SkyrimNet Spank"
        name = "spank_ass"
        Debug.Trace("[SNBaka.ST] OnSpankHeat: no set chosen -- defaulting to our shipped set (SkyrimNet Spank / spank_ass) (REV-184 D5)")
    EndIf
    If ApplyTattoo(akTarget, section, name, StorageUtil.GetIntValue(p, "SNBaka.ST.SpankSetColor", -1), True, "spank")
        Debug.Trace("[SNBaka.ST] OnSpankHeat: applied '" + name + "' (" + section + ") to " + akTarget.GetDisplayName())
    EndIf
EndFunction

; Defeat/downed event: called from the motherboard's defeat path.
Function OnDefeat(Actor akVictim) Global
    Actor p = Game.GetPlayer()
    If !akVictim || StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1
        Return
    EndIf
    If StorageUtil.GetIntValue(p, "SNBaka.ST.ApplyOnDefeat", 1) != 1
        Return
    EndIf
    String section = StorageUtil.GetStringValue(p, "SNBaka.ST.DefeatSetSection", "")
    String name = StorageUtil.GetStringValue(p, "SNBaka.ST.DefeatSetName", "")
    If section == "" || name == ""
        Return
    EndIf
    If ApplyTattoo(akVictim, section, name, StorageUtil.GetIntValue(p, "SNBaka.ST.DefeatSetColor", -1), True, "defeat")
        Debug.Trace("[SNBaka.ST] OnDefeat: applied '" + name + "' (" + section + ") to " + akVictim.GetDisplayName())
    EndIf
EndFunction

; Escalation handoff event: called from the motherboard's escalation path.
Function OnEscalation(Actor akVictim) Global
    Actor p = Game.GetPlayer()
    If !akVictim || StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1
        Return
    EndIf
    If StorageUtil.GetIntValue(p, "SNBaka.ST.ApplyOnEscalation", 0) != 1
        Return
    EndIf
    String section = StorageUtil.GetStringValue(p, "SNBaka.ST.EscalationSetSection", "")
    String name = StorageUtil.GetStringValue(p, "SNBaka.ST.EscalationSetName", "")
    If section == "" || name == ""
        Return
    EndIf
    If ApplyTattoo(akVictim, section, name, StorageUtil.GetIntValue(p, "SNBaka.ST.EscalationSetColor", -1), True, "escalation")
        Debug.Trace("[SNBaka.ST] OnEscalation: applied '" + name + "' (" + section + ") to " + akVictim.GetDisplayName())
    EndIf
EndFunction

; ------------------------------------------------------------------
; FADING (NG-gated) ? v1 SCOPE DECISION, RECORDED (user ruling, this rev):
; minimal-LLM-context v1 ships hard on/off for module-applied sets; the NG alpha-step
; fade curve (apply_overlay_ex) is deferred to the tweak pass/v2 with its own gate report.
; Rationale: the spank marks' own fade (FadeActorTats) is already NG-blind remove/re-add;
; a second fade path in v1 doubles the surface needing dogfood.
; ------------------------------------------------------------------

; ------------------------------------------------------------------
; REV-150 (2026-10-24) - TATTOO v2 SESSION 1: APPLIED-STATE MODEL (4.2)
; + VISIBILITY CASCADE (4.1) + FORCED-TATTOO SERVICE (4.3)
; Spec of record: slavetats.md REV-134e 6.1-6.3 + the planner's Tattoo
; Application section. Batch mode: pure Papyrus + content; NO DLL/esp.
; ------------------------------------------------------------------

; 4.2 helper: resolve the SlaveTats AREA (Body/Face/Hands/Feet) a section/name
; pair lives on, by walking the NG/SE cache (same shape-tolerant walk as
; GetSetNames). Returns "" when not found (entry stores area "" -> layer-1
; reads it as Body-class torso coverage by default, honestly coarse).
String Function _ResolveAreaFor(String asSection, String asName) Global
    String result = ""
    If !Installed() || asSection == "" || asName == ""
        Return result
    EndIf
    ; S316: the native pack index answers first; the cache walk stays as the fallback.
    result = DeDService.STArea(asSection, asName)
    If result != ""
        Return result
    EndIf
    Int cache = SlaveTats.acquire_cache()
    If cache == 0
        Return result
    EndIf
    Int dom = JMap.getObj(cache, "default")
    If dom != 0
        String[] areas = JMap.allKeysPArray(dom)
        Int a = 0
        While a < areas.Length && result == ""
            Int area = JMap.getObj(dom, areas[a])
            If area != 0
                Int sec = JMap.getObj(area, asSection)
                If sec != 0
                    If JValue.isArray(sec)
                        Int c = JArray.count(sec)
                        Int n = 0
                        While n < c && result == ""
                            If JMap.getStr(JArray.getObj(sec, n, 0), "name") == asName
                                result = areas[a]
                            EndIf
                            n += 1
                        EndWhile
                    Else
                        String[] names = JMap.allKeysPArray(sec)
                        Int n = 0
                        While n < names.Length && result == ""
                            If names[n] == asName
                                result = areas[a]
                            EndIf
                            n += 1
                        EndWhile
                    EndIf
                EndIf
            EndIf
            a += 1
        EndWhile
    EndIf
    SlaveTats.release_cache()
    Return result
EndFunction

; 4.2: freshness band for an apply timestamp (real-time seconds). Bands per
; the cum fragment precedent (0175: <600 fresh / <3600 drying / else faded);
; timestamp 0 = legacy entry (pre-REV-150) -> "unknown".
String Function FreshnessBand(Float afStamp, Float afNow = -1.0) Global
    If afStamp <= 0.0
        Return "unknown"
    EndIf
    If afNow < 0.0
        afNow = Utility.GetCurrentRealTime()
    EndIf
    Float age = afNow - afStamp
    If age < 0.0
        age = 0.0    ; clock reset / new session - never band-negative
    EndIf
    If age < 600.0
        Return "fresh"
    ElseIf age < 3600.0
        Return "drying"
    EndIf
    Return "faded"
EndFunction

; 4.2: parse an applied entry into its parts (positional; absent trailing
; fields default). [0]=section [1]=name [2]=color(-1 class) [3]=mode
; [4]=area [5]=timestamp.
String[] Function _EntryParts(String asEntry) Global
    String[] p = Utility.CreateStringArray(6, "")
    p[2] = "-1"
    If asEntry == ""
        Return p
    EndIf
    String[] f = StringUtil.Split(asEntry, "|")
    Int i = 0
    While i < f.Length && i < 6
        p[i] = f[i]
        i += 1
    EndWhile
    Return p
EndFunction

; 4.1 LAYER 1 - the coverage-default table (vanilla, always available).
; Maps a SlaveTats area to the armor slot whose worn form covers it:
;   Body -> slot 32 (body/cuirass)   Hands -> slot 33 (gloves)
;   Feet  -> slot 37 (boots)        Face  -> slot 30 (head/hair)
; Honest coarseness: the pack "Body" area spans torso/back/legs skin; a
; cuirass is the vanilla coverage proxy for the class. slot N = bit N-30.
Int Function _AreaSlotMask(String asArea) Global
    If asArea == "Hands"
        Return Math.LeftShift(1, 33 - 30)
    ElseIf asArea == "Feet"
        Return Math.LeftShift(1, 37 - 30)
    ElseIf asArea == "Face"
        Return Math.LeftShift(1, 30 - 30)
    EndIf
    Return Math.LeftShift(1, 32 - 30)    ; Body (and ""/unknown) -> body slot
EndFunction

; 4.1 LAYER 2 - revealing-armor keyword exceptions. REV-150 3.3 VERDICT:
; NOT BUILT - the installed packs' json metadata carries ONLY
; name/section/texture/area/credit (probed read-only, anal.json + Femboy.json
; cited); the "revealing" keyword class lives in the ARMOR mods' esps, and no
; source-resolvable keyword IDs exist in any readable tree. Per the spec'd
; fallback order the cascade runs layer 1 + layer 3; this stub keeps the
; layer-2 extension point named + sentinel'd, never silently true.
Bool Function _RevealingKeywordException(Actor akTarget, Int aiSlotMask) Global
    Return False
EndFunction

; 4.1 LAYER 3 - DD occlusion, presence-gated. REV-150 3.3/6.2 VERDICT: DD IS
; installed (DeviousDevices.dll, SexLab - Devious Devices NG folder cited)
; but the zad_ keyword FORM IDS are NOT source-resolvable (Devious Devices -
; BRRF.esp is fully compressed - zero plain-text zad_ strings; the SE patch
; esp carries zad_ strings in non-KEYM contexts only), so an occlusion read
; cannot be built pure-Papyrus this session. Presence is reported (probe
; pattern = NGDetected); occlusion stays not-blocking, sentinel'd - the gap
; is surfaced, not papered over. Needs DD form IDs (a source probe) or a DD
; script-surface bridge decision at a later session.
Bool Function _DDPresent() Global
    Return SKSE.GetPluginVersion("DeviousDevices") > 0
EndFunction

; 4.1: per-actor VISIBILITY resolution - which applied tattoos are
; observable. Read-only query surface (the LLM/cue consumers of later
; passes); ASCII sentinel per resolve. Returns one line per applied entry:
;   "section|name|area|band|0-or-1|reason"
; reason strings: layer1-covered / layer1-exposed /
; layer1-exposed-dd-occlusion-unresolved.
String[] Function ResolveVisibility(Actor akTarget) Global
    String[] noLines = Utility.CreateStringArray(0)
    If !akTarget
        Return noLines
    EndIf
    Int cnt = StorageUtil.StringListCount(akTarget, "SNBaka.ST.Applied")
    If cnt == 0
        Return noLines
    EndIf
    Bool dd = _DDPresent()
    Int exposed = 0
    String[] out = Utility.CreateStringArray(0)
    Int i = 0
    While i < cnt
        String[] p = _EntryParts(StorageUtil.StringListGet(akTarget, "SNBaka.ST.Applied", i))
        String area = p[4]
        If area == ""
            area = "Body"    ; unknown area (legacy entry) - body-class default, coarse
        EndIf
        Int mask = _AreaSlotMask(area)
        Bool covered = akTarget.GetWornForm(mask) != None
        If _RevealingKeywordException(akTarget, mask)
            covered = False    ; unreachable this session (layer-2 stub) - kept for the extension point
        EndIf
        Bool obs = !covered
        String reason = "layer1-covered"
        If obs
            reason = "layer1-exposed"
            If dd
                reason = "layer1-exposed-dd-occlusion-unresolved"    ; named gap: DD may occlude, unreadable this session
            EndIf
            exposed += 1
        EndIf
        out = PapyrusUtil.PushString(out, p[0] + "|" + p[1] + "|" + area + "|" + FreshnessBand(p[5] as Float) + "|" + (obs as Int) + "|" + reason)
        i += 1
    EndWhile
    Debug.Trace("[SNBaka.ST] ResolveVisibility: " + akTarget.GetDisplayName() + " entries=" + cnt + " exposed=" + exposed + " dd-present=" + dd + " (layer2=skip: no source-resolvable keyword IDs, REV-150 3.3 verdict)")
    Return out
EndFunction

; 4.3: the forced-tattoo SERVICE (the motherboard executor owns the gates,
; the downed-menu cue, and the body-compatibility verdict; this picks the set
; and applies). Set pick: the DEFEAT set first (the downed context), the
; spank set as fallback. Composes with Strip naturally (post-strip skin is
; the exposed canvas). Refusals are reason-coded traces (empty-state
; refusals per the ruling-2B service contract).
Bool Function ForcedTattoo(Actor akAggressor, Actor akVictim, Bool abVisible = False) Global
    If !akAggressor || !akVictim
        Debug.Trace("[SNBaka.ST] ForcedTattoo: REFUSED [null] - null actor leg")
        Return False
    EndIf
    If !Installed()
        Debug.Trace("[SNBaka.ST] ForcedTattoo: REFUSED [absent] - SlaveTats not installed")
        Return False
    EndIf
    Actor p = Game.GetPlayer()
    If StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1
        Debug.Trace("[SNBaka.ST] ForcedTattoo: REFUSED [disabled] - module master gate off")
        Return False
    EndIf
    ; Leg 5 / T1 (D-T1, D-T2): the defeat/spank slot sets are retired. The forced service picks
    ; from the Forced method's enabled TATTOO packs, body-compat screened (curate-before-pick;
    ; the REV-150.1 male whitelist rides inside _CuratedCandidates via _WearableBy).
    String[] pick
    If abVisible
        pick = CuratedVisiblePick(akVictim, "forced", "tattoo")   ; S377 AC4d
    Else
        pick = CuratedLLMPick(akVictim, "forced")
    EndIf
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        Debug.Trace("[SNBaka.ST] ForcedTattoo: REFUSED [noeligible] - no enabled Forced tattoo pack has an entry " + akVictim.GetDisplayName() + " can wear -- T1")
        Return False
    EndIf
    Debug.Trace("[SNBaka.ST] ForcedTattoo: Forced-method pick '" + pick[1] + "' (" + pick[0] + ") -- T1")
    Bool ok = ApplyTattoo(akVictim, pick[0], pick[1], -1, True, "forced")
    _NoteForced(akVictim, pick, ok)
    Return ok
EndFunction

; S377 AC4d (DeD Downed, your fight: an encounter's forced makeup was black paint on the right toenails - nothing you
; would notice): the curated candidates on the Face or Body area first (an entry with no area counts as Body, as
; layer 1 reads it); any curated candidate when none is there.
String[] Function CuratedVisiblePick(Actor akTarget, String asMethod = "forced", String asStyle = "tattoo") Global
    String[] out = Utility.CreateStringArray(2, "")
    String[] cands = _CuratedCandidates(akTarget, asMethod, asStyle)
    If cands.Length == 0
        Return CuratedLLMPick(akTarget, asMethod, asStyle)
    EndIf
    String[] vis = Utility.CreateStringArray(cands.Length, "")
    Int n = 0
    Int i = 0
    While i < cands.Length
        Int sep = StringUtil.Find(cands[i], "|")
        If sep > 0
            String area = _ResolveAreaFor(StringUtil.Substring(cands[i], 0, sep), StringUtil.Substring(cands[i], sep + 1))
            If area == "Face" || area == "Body" || area == ""
                vis[n] = cands[i]
                n += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    String pick = ""
    If n > 0
        pick = vis[Utility.RandomInt(0, n - 1)]
    Else
        pick = cands[Utility.RandomInt(0, cands.Length - 1)]
    EndIf
    Int sep2 = StringUtil.Find(pick, "|")
    out[0] = StringUtil.Substring(pick, 0, sep2)
    out[1] = StringUtil.Substring(pick, sep2 + 1)
    Debug.Trace("[SNBaka.ST] CuratedVisiblePick: " + n + " of " + cands.Length + " " + asStyle + " candidates on face / body -> '" + out[1] + "' -- S377 AC4d")
    Return out
EndFunction

; S377 (the DeD Downed defeat history): what the last forced tattoo / makeup on this actor was, for DeD's report
Function _NoteForced(Actor akVictim, String[] akPick, Bool abOk) Global
    If !akVictim
        Return
    EndIf
    If !abOk || akPick.Length < 2
        StorageUtil.SetStringValue(akVictim, "SNBaka.ST.LastForced", "")
        Return
    EndIf
    String area = _ResolveAreaFor(akPick[0], akPick[1])
    String what = "'" + akPick[1] + "'"
    If area != ""
        what = what + " (" + area + ")"
    EndIf
    StorageUtil.SetStringValue(akVictim, "SNBaka.ST.LastForced", what)
EndFunction

; REV-150.1: pick a random male-curated entry from the discovered cache.
; Pool pass = sections that pass MaleMayWear at section level (the
; Gay - */Femboy class auto-whitelists whole sections; other sections
; pass only when their own title text is anatomy-clean), then roll a
; section and screen its entries by name. Bounded at 8 section rolls ?
; this rides the forced path, not a hot loop.
String[] Function _PickCuratedForMale() Global
    String[] empty = Utility.CreateStringArray(2, "")
    If !Installed()
        Return empty
    EndIf
    String[] sections = GetSections()
    If sections.Length == 0
        Return empty
    EndIf
    String[] secPool = Utility.CreateStringArray(sections.Length, "")
    Int poolN = 0
    Int i = 0
    While i < sections.Length
        If MaleMayWear(sections[i], "")
            secPool[poolN] = sections[i]
            poolN += 1
        EndIf
        i += 1
    EndWhile
    If poolN == 0
        Return empty
    EndIf
    Int attempts = 0
    While attempts < 8
        String sec = secPool[Utility.RandomInt(0, poolN - 1)]
        String[] names = GetSetNames(sec)
        Int j = 0
        While j < names.Length
            If MaleMayWear(sec, names[j])
                String[] hit = Utility.CreateStringArray(2, "")
                hit[0] = sec
                hit[1] = names[j]
                Return hit
            EndIf
            j += 1
        EndWhile
        attempts += 1
    EndWhile
    Return empty
EndFunction

; ------------------------------------------------------------------
; LIFECYCLE (presence nudge from the motherboard, BakaSL pattern)
; ------------------------------------------------------------------

Function Arm() Global
    Debug.Trace("[SNBaka] module-arm: SlaveTats presence=" + Installed() + " NG=" + NGDetected())
    ; REV-157: the prompt-layer decorators (the 0175/132b registration
    ; class -- module-owned, idempotent every arm pass).
    Int rcFacts = SkyrimNetApi.RegisterDecorator("get_ded_marks", "SNBaka_SlaveTatsModule", "GetDedMarks")
    Int rcAny = SkyrimNetApi.RegisterDecorator("get_ded_marks_any", "SNBaka_SlaveTatsModule", "GetDedMarksAny")
    Debug.Trace("[SNBaka.ST] decorator register: get_ded_marks rc=" + rcFacts + " get_ded_marks_any rc=" + rcAny + " (REV-157)")
    ; S365 P3: "not a mark" defaults, once per save -- Bathing in Skyrim's dirt overlays and the TSS5062 cum decals
    ; are filed as makeup (every tattoo surface skips makeup) and switched off for both application methods (the
    ; makeup lanes never pick them). The panel can change any of them afterwards.
    Actor pst = Game.GetPlayer()
    If StorageUtil.GetIntValue(pst, "SNBaka.ST.S365Defaults", 0) == 0
        StorageUtil.SetIntValue(pst, "SNBaka.ST.S365Defaults", 1)
        String[] nm = New String[11]
        nm[0] = "Bathing In Skyrim"
        nm[1] = "Facial sperm"
        nm[2] = "Chest sperm"
        nm[3] = "Groin sperm"
        nm[4] = "Ass sperm"
        nm[5] = "Body sperm"
        nm[6] = "Facial sperm-heavy"
        nm[7] = "Chest sperm-heavy"
        nm[8] = "Groin sperm-heavy"
        nm[9] = "Ass sperm-heavy"
        nm[10] = "Body sperm-heavy"
        Int i = 0
        While i < nm.Length
            StorageUtil.StringListAdd(pst, "SNBaka.ST.StyleMakeup", nm[i], False)
            StorageUtil.StringListAdd(pst, "SNBaka.ST.Off.forced", nm[i], False)
            StorageUtil.StringListAdd(pst, "SNBaka.ST.Off.voluntary", nm[i], False)
            i += 1
        EndWhile
        Debug.Trace("[SNBaka.ST] S365 P3: not-a-mark defaults seeded (" + nm.Length + " sections: BiS dirt + TSS5062 cum decals)")
    EndIf
EndFunction

; ------------------------------------------------------------------
; REV-156 ? AMBIENT EXPOSURE PASS (daemon-tick consumer)
; ------------------------------------------------------------------
; *** RETIREMENT BANNER (REV-156, 2026-10-24): the v1 ObservationPass
; (REV-74 rider 3 ? player-only, ~4 game-hour cadence via
; SNBaka.ST.ObserveHours, heartbeat-dispatched from the motherboard's
; OnUpdateGameTime) is RETIRED. Superseded by THIS pass: visibility-gated
; (the REV-150 cascade's layer-1 truth), any nearby actor, any visible
; mark (foreign marks included ? the 3.3 verdict), daemon-tick cadence
; in both modes (the motherboard hook is _DaemonTick). History lives in
; git; the shipped tree carries exactly one ambient observation pass.
; The MCM "Ambient Observation Cues" toggle (SNBaka.ST.Observe) is
; FOLDED to this pass as its master gate. Records: slavetats.md REV-156 +
; PROJECT_STATE section 178.
;
; SHAPE (user rulings, REV-156 exchange):
;   - fires from the DAEMON TICK at ~35% likelihood when a tattoo is
;     VISIBLE (key SNBaka.ST.AmbientPct, default 35, MCM slider
;     "Ambient Exposure Chance"); fail = silent-with-sentinel.
;   - NO tattoos or none visible = skip the prompt entirely (sentinel
;     trace only ? no dead weight).
;   - per-actor exposure cooldown (the muse-floor pattern, real-time):
;     key SNBaka.ST.AmbientLast, floor SNBaka.ST.AmbientFloor
;     (default 600s; surfaced at the gate report).
;   - ANY visible mark counts (foreign-marks verdict: query_applied_tattoos
;     reads the framework's own applied bookkeeping, so marks applied by
;     other means ? SlaveTats-direct, other mods ? are reacted to too;
;     recommended + adopted, surfaced for confirmation).
;   - the cue branches on APPLICATION-SPECIFIC information: LOCATION
;     (v3 area), the SPECIFIC tattoo name, the wearer, and the wearer's
;     observable arousal tier (the REV-82 witness-chain clause wording
;     of record via _ArousalClause, self-keyed standard ? the reacting
;     NPC is unknown at fire time, so the wearer's observable state
;     carries the register; recorded interpretation, user-correctable).
;   - sdb_tattoo_observed_narr = the OPTIONAL direct-narration second
;     surface (MCM "Tattoo Ambient Narration", DEFAULT OFF, key
;     SNBaka.ST.AmbientNarr; eventType-only yaml
;     sdb_tattoo_observed_narr ? the 134f/153/154 pattern). Cue always;
;     narration the gated second surface.
; Receipt standard (4.8): every roll outcome, cooldown skip, fire, and
; narr fire/gated-skip is sentinel'd; ASCII throughout.
; ------------------------------------------------------------------
Function AmbientExposurePass() Global
    Actor p = Game.GetPlayer()
    If !p || !Installed()
        Return
    EndIf
    If StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1
        Return
    EndIf
    If StorageUtil.GetIntValue(p, "SNBaka.ST.Observe", 1) != 1
        Debug.Trace("[SNBaka.ST] ambient: master gate off (SNBaka.ST.Observe=0) - skip -- REV-156")
        Return
    EndIf
    ; --- the marked-population walk (pool-convention radius 2500, the
    ; daemon-scan class; children excluded like the pools; the dead and
    ; the too-far are walk-neutral). Up to 8 wearers recorded; the pick
    ; rotates by chance (the v1 recorded scope decision, generalized).
    Actor[] wearers = New Actor[8]
    Int nW = 0
    Actor[] all = PO3_SKSEFunctions.GetActorsByProcessingLevel(0)
    Int i = 0
    While i < all.Length && nW < 8
        ; REV-167c 2.4 (community performance fold, DEFENSIVE HARDENING for
        ; crowded cells / NGVO-class loadouts): yield 0.01s every 4 processed
        ; entries so the walk shares the VM frame with the rest of the game.
        ; The finder's careful design point is preserved -- NO query handle is
        ; held across the wait: GetActorsByProcessingLevel returns a plain
        ; Papyrus array (a snapshot copy), so nothing engine-side is open
        ; during Utility.Wait. Cadence/chance rules unchanged (their note):
        ; this only spreads the walk's cost, the roll/cooldown logic below is
        ; untouched. Our 8-wearer cap makes this rarely-load-bearing; adopted
        ; as hardening for the wild-NGVO case.
        If i > 0 && (i % 4) == 0
            Utility.Wait(0.01)
        EndIf
        Actor a = all[i]
        If a && !a.IsDead() && !a.IsChild() && a.GetDistance(p) <= 2500.0
            If _FirstVisibleMark(a) != ""
                wearers[nW] = a
                nW += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    ; PO3's processing-level list does not reliably include the player ?
    ; the player's own visible marks count too (witness reactions key on
    ; the wearer's state; the wearer may be the player).
    If nW < 8 && _FirstVisibleMark(p) != ""
        wearers[nW] = p
        nW += 1
    EndIf
    If nW == 0
        Debug.Trace("[SNBaka.ST] ambient: no visible marks in radius - skip the prompt entirely (no dead weight) -- REV-156")
        Return
    EndIf
    Actor ak = wearers[Utility.RandomInt(0, nW - 1)]
    ; per-actor exposure cooldown (muse-floor pattern, real-time seconds)
    Float now = Utility.GetCurrentRealTime()
    Float floorS = StorageUtil.GetFloatValue(p, "SNBaka.ST.AmbientFloor", 600.0)
    If floorS > 0.0 && now - StorageUtil.GetFloatValue(ak, "SNBaka.ST.AmbientLast", -99999.0) < floorS
        Debug.Trace("[SNBaka.ST] ambient: cooldown skip - " + ak.GetDisplayName() + " was exposed recently (floor=" + floorS + "s) -- REV-156")
        Return
    EndIf
    Int pct = StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientPct", 35)
    Int roll = Utility.RandomInt(1, 100)
    If roll > pct
        Debug.Trace("[SNBaka.ST] ambient: roll failed (" + roll + " > " + pct + "%) - silent-with-sentinel, no prompt -- REV-156")
        Return
    EndIf
    String[] m = StringUtil.Split(_FirstVisibleMark(ak), "|")
    String loc = "their exposed skin"
    If m.Length > 2 && m[2] == "Body"
        loc = "their exposed torso"
    ElseIf m.Length > 2 && m[2] == "Face"
        loc = "their face"
    ElseIf m.Length > 2 && m[2] == "Hands"
        loc = "their bare hands"
    ElseIf m.Length > 2 && m[2] == "Feet"
        loc = "their bare feet"
    EndIf
    StorageUtil.SetFloatValue(ak, "SNBaka.ST.AmbientLast", now)
    ; Cue (mandatory): branched on location + the specific mark + the
    ; wearer. Register entry 35 DRAFT (branch wordings at the user's pen).
    ; REV-157 SLIM (ruling (b), register entry 36): the cue drops to
    ; NUDGE-CLASS wording -- the standing facts (visible marks on self /
    ; others, section + name + location) now live in the get_ded_marks
    ; bio fragment (0177_ded_tattoos.prompt) and the application
    ; specifics stay in the APPLICATION events (sdb_tattoo_applied,
    ; ruling (a), untouched).
    ; REV-161 3.2 recast (register DRAFT): the observed cue drops the
    ; wearer's immediate-reaction clause (_ArousalClause -- the wearer's
    ; in-the-moment reaction is the APPLIED cue's territory only,
    ; sdb_tattoo_applied); the AMBIENT carries OTHERS noticing the mark,
    ; with the wearer optionally re-noticing it later (catching the
    ; looks). Narration-voice standard; others-first framing.
    SkyrimNetApi.RegisterEvent("sdb_tattoo_observed", \
        ak.GetDisplayName() + " has a tattoo showing on " + loc + ": " + DescriptionOfWorn(m[0], m[1]) + ". Anyone close enough sees the mark; those who notice it react in their own way, and the wearer may catch their looks and grow newly aware of it too.", \
        ak, ak)
    Debug.Trace("[SNBaka.ST] ambient: FIRED sdb_tattoo_observed - wearer=" + ak.GetDisplayName() + " mark='" + m[1] + "' (" + m[0] + ") area=" + m[2] + " roll=" + roll + "/" + pct + "% -- REV-156")
    ; Narration (gated second surface, DEFAULT OFF).
    If StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientNarr", 0) == 1
        SkyrimNetApi.RegisterEvent("sdb_tattoo_observed_narr", \
            "A visible tattoo on a nearby character has drawn attention.", \
            ak, ak)
        Debug.Trace("[SNBaka.ST] ambient: narr FIRED (sdb_tattoo_observed_narr, MCM Tattoo Ambient Narration ON) -- REV-156")
    Else
        Debug.Trace("[SNBaka.ST] ambient: narr GATED-SKIP (MCM Tattoo Ambient Narration OFF, default) -- REV-156")
    EndIf
EndFunction

; The first VISIBLE mark on an actor, any source (the 3.3 foreign-marks
; verdict): "section|name|area", or "" when nothing visible. Layer-1
; truth only (the coverage-default table; layers 2/3 stay named-gap per
; the REV-150 3.3 verdict ? no re-attempting). query_applied_tattoos
; reads the FRAMEWORK's own applied bookkeeping (JFormDB), so marks
; applied by any means are enumerated ? module-owned and foreign alike.
String Function _FirstVisibleMark(Actor akTarget) Global
    String empty = ""
    If !akTarget || !Installed()
        Return empty
    EndIf
    ; pool pattern (the installed SlaveTats source's own convention --
    ; has_applied_tattoos_with_attribute): one pooled query handle per
    ; call, released wholesale by cleanPool (no per-handle release).
    Int matches = JValue.addToPool(JArray.object(), "SNBaka-ST-AmbientQuery")
    String hit = ""
    Bool qErr = SlaveTats.query_applied_tattoos(akTarget, 0, matches)
    If qErr
        Debug.Trace("[SNBaka.ST] _FirstVisibleMark: query_applied_tattoos error on " + akTarget.GetDisplayName() + " -- REV-156")
    Else
        Int n = JArray.count(matches)
        Int i = 0
        While i < n && hit == ""
            Int e = JArray.getObj(matches, i)
            String area = JMap.getStr(e, "area")
            If area == ""
                area = "Body"    ; unknown area - body-class default, coarse (the ResolveVisibility convention)
            EndIf
            If akTarget.GetWornForm(_AreaSlotMask(area)) == None
                ; REV-185: spank-makeup marks are invisible to the tattoo
                ; surfaces (the ambient pass + the witness eligibility read);
                ; reserved to the spank event's own trigger.
                If !_SectionIsSpankMakeup(JMap.getStr(e, "section"))
                    hit = JMap.getStr(e, "section") + "|" + JMap.getStr(e, "name") + "|" + area
                EndIf
            EndIf
            i += 1
        EndWhile
    EndIf
    JValue.cleanPool("SNBaka-ST-AmbientQuery")
    Return hit
EndFunction

; REV-156 4.5/4.6: validate an LLM-chosen (section, name) against the
; live pack cache. Returns "section|name" as a 2-slot array; "" on
; refuse. Invalid section -> random section; invalid name -> random
; name from the chosen section (bounded, sentinel'd fallbacks ? the LLM
; guidance points at the cache, the fallback keeps the lane functional
; on a stray pick). Body-compat is NOT screened here ? the ApplyTattoo
; choke point owns it ([male-not-curated], the REV-150.1 class).
String[] Function ValidatePick(String asSection, String asName) Global
    String[] out = Utility.CreateStringArray(2, "")
    String[] sections = GetSections()
    If sections.Length == 0
        Debug.Trace("[SNBaka.ST] ValidatePick: REFUSED [nopacks] - no sections discovered -- REV-156")
        Return out
    EndIf
    String sec = asSection
    If sections.Find(sec) < 0
        Debug.Trace("[SNBaka.ST] ValidatePick: section '" + asSection + "' not in cache - random fallback -- REV-156")
        sec = sections[Utility.RandomInt(0, sections.Length - 1)]
    EndIf
    String[] names = GetSetNames(sec)
    If names.Length == 0
        Debug.Trace("[SNBaka.ST] ValidatePick: REFUSED [emptyset] - section '" + sec + "' has no entries -- REV-156")
        Return out
    EndIf
    String nm = asName
    If names.Find(nm) < 0
        Debug.Trace("[SNBaka.ST] ValidatePick: name '" + asName + "' not in '" + sec + "' - random fallback -- REV-156")
        nm = names[Utility.RandomInt(0, names.Length - 1)]
    EndIf
    out[0] = sec
    out[1] = nm
    Return out
EndFunction

; [REV-178e] LLM-lane curated picking: EXCLUDES event makeup AND pre-screens
; body-compat (curate-before-pick). The LLM lanes are agent/dialogue-initiated
; decoration lanes -- the event-consequence textures (Baka's hardcoded
; "SkyrimNet Spank" heat/tear/breast marks and the three MCM degradation-set
; slots spank/defeat/escalation) are reserved to their event hooks. User
; ruling (supersedes the REV-164 configured-set preference): a "brand them
; with a tattoo" narration must never resolve to spank redness. Rider 2:
; MaleMayWear screening moved INTO the pick (male targets can no longer be
; handed a pick the choke point will then refuse) -- the ApplyTattoo choke
; point stays as the belt, the pick is now the suspenders.

; Shared event-makeup section list: Baka's hardcoded event section + the
; three configured MCM degradation-set slot sections ("" when unconfigured).
String[] Function _EventSections() Global
    Actor p = Game.GetPlayer()
    String[] excluded = Utility.CreateStringArray(4, "")
    excluded[0] = "SkyrimNet Spank"
    excluded[1] = StorageUtil.GetStringValue(p, "SNBaka.ST.SpankSetSection", "")
    excluded[2] = StorageUtil.GetStringValue(p, "SNBaka.ST.DefeatSetSection", "")
    excluded[3] = StorageUtil.GetStringValue(p, "SNBaka.ST.EscalationSetSection", "")
    Return excluded
EndFunction

Bool Function _SectionIsEvent(String asSection) Global
    If asSection == ""
        Return False
    EndIf
    Return _EventSections().Find(asSection) >= 0
EndFunction

; ------------------------------------------------------------------
; REV-185 - SPANK-MAKEUP BLACKLIST (user ruling, Issue-class): the
; spank pack ("SkyrimNet Spank": spank01-03 redness, spank_ass /
; spank_breasts heat, tears1-3, sob1-2, drool1 - and any MCM-configured
; SpankSetSection) is EVENT MAKEUP, not tattoo content. Its narration
; belongs to the spank event's own trigger (sdb_spanked); the immediate
; (sdb_tattoo_applied) and ambient/observable (sdb_tattoo_observed,
; get_ded_marks / get_ded_marks_any) tattoo surfaces must NEVER react to
; it. The three MCM degradation-set slots (defeat/escalation) stay
; tattoo-visible per the REV-178e ruling; only the SPANK lane is
; blacklisted here. A separate trigger pack for these textures is a
; down-the-road item, ruled out for now.
; ------------------------------------------------------------------
Bool Function _SectionIsSpankMakeup(String asSection) Global
    If asSection == ""
        Return False
    EndIf
    ; Leg 5 / T1: the spank slot is retired (D-T2); the REV-185 rule now covers every pack the
    ; player (or the name guess) files as MAKEUP - makeup is never narrated as a tattoo (4.2).
    If asSection == "SkyrimNet Spank"
        Return True
    EndIf
    Return StyleOf(asSection) == "makeup"
EndFunction

; Body-compat pre-screen (the REV-150.1 class, hoisted out of the choke
; point so picks are wearable by construction; the choke point remains).
Bool Function _WearableBy(Actor akTarget, String asSection, String asName) Global
    If !akTarget
        Return True
    EndIf
    Return _IsFemaleClass(akTarget) || MaleMayWear(asSection, asName)
EndFunction

; Flat "section|name" candidate list across all non-event sections,
; body-compat screened for akTarget. Two-pass (count then fill) -- no
; SKSE resize helpers assumed.
String[] Function _CuratedCandidates(Actor akTarget, String asMethod = "forced", String asStyle = "tattoo") Global
    String[] sections = GetSections()
    Int cnt = 0
    Int i = 0
    While i < sections.Length
        If _PackEligible(sections[i], asMethod, asStyle)
            String[] names = GetSetNames(sections[i])
            Int j = 0
            While j < names.Length
                If _WearableBy(akTarget, sections[i], names[j])
                    cnt += 1
                EndIf
                j += 1
            EndWhile
        EndIf
        i += 1
    EndWhile
    String[] result = Utility.CreateStringArray(cnt, "")
    Int k = 0
    i = 0
    While i < sections.Length && k < cnt
        If _PackEligible(sections[i], asMethod, asStyle)
            String[] names = GetSetNames(sections[i])
            Int j = 0
            While j < names.Length && k < cnt
                If _WearableBy(akTarget, sections[i], names[j])
                    result[k] = sections[i] + "|" + names[j]
                    k += 1
                EndIf
                j += 1
            EndWhile
        EndIf
        i += 1
    EndWhile
    Return result
EndFunction

; Random curated pick for the unnamed LLM lane (ApplyTattoo). Returns a
; 2-slot array; empty on refuse ([noeligible] no non-event body-compatible
; entry exists).
String[] Function CuratedLLMPick(Actor akTarget, String asMethod = "forced", String asStyle = "tattoo") Global
    String[] out = Utility.CreateStringArray(2, "")
    String[] cands = _CuratedCandidates(akTarget, asMethod, asStyle)
    If cands.Length == 0
        Debug.Trace("[SNBaka.ST] CuratedLLMPick: REFUSED [noeligible] - no non-event body-compatible entry (SkyrimNet Spank / configured degradation sets / male whitelist exclusions) -- REV-178e")
        Return out
    EndIf
    String pick = cands[Utility.RandomInt(0, cands.Length - 1)]
    Int sep = StringUtil.Find(pick, "|")
    out[0] = StringUtil.Substring(pick, 0, sep)
    out[1] = StringUtil.Substring(pick, sep + 1)
    Return out
EndFunction

; [REV-178e rider 4 / S250] COMPACT curated pack listing for the selection
; ask's packList field (user direction: extract the packs and list the tattoo
; NAMES only -- bullet-compact, "Section: name; name; ..." sections joined by
; " | ", body-compat screened per target). The rider-2 curation rides into
; the ask: event-makeup sections ("SkyrimNet Spank" + the three MCM
; degradation-set sections) never appear here. User ruling 2: NO per-section
; cap -- the global whole-line truncation guard is the only bound (bites only
; on mega-pack installs; drops WHOLE sections with a receipt, never
; mid-name). Cap 2400: the compact names-only shape buys roughly 3x the
; roster per character vs a verbose listing.
String Function CuratedPackText(Actor akTarget, Int aiMaxLen = 2400, String asMethod = "forced") Global
    String[] sections = GetSections()
    If sections.Length == 0
        Return ""
    EndIf
    String out = ""
    Int i = 0
    While i < sections.Length
        If _PackEligible(sections[i], asMethod)
            String[] names = GetSetNames(sections[i])
            String line = ""
            Int j = 0
            While j < names.Length
                If names[j] != "" && _WearableBy(akTarget, sections[i], names[j])
                    If line != ""
                        line = line + "; "
                    EndIf
                    line = line + names[j]
                    String dsc = DeDService.STDescription(sections[i], names[j])   ; S326
                    If dsc != ""
                        line = line + " (" + dsc + ")"
                    EndIf
                EndIf
                j += 1
            EndWhile
            If line != ""
                String full = sections[i] + ": " + line
                If StringUtil.GetLength(out) + StringUtil.GetLength(full) + 3 > aiMaxLen
                    Debug.Trace("[SNBaka.ST] CuratedPackText: cap " + aiMaxLen + " reached - dropping '" + sections[i] + "' and remaining sections (whole-line guard, S244 Leg 3.1 discipline) -- REV-178e rider 4 receipt")
                    i = sections.Length    ; break the outer loop
                Else
                    If out != ""
                        out = out + " | "
                    EndIf
                    out = out + full
                EndIf
            EndIf
        EndIf
        i += 1
    EndWhile
    Return out
EndFunction

; [REV-178e rider 4 / S250] compact one-line summary of the target's
; currently module-applied tattoos ("section/name; section/name") for the
; ask's anti-reapply context field; "" when none applied.
String Function CuratedAppliedText(Actor akTarget) Global
    If !akTarget
        Return ""
    EndIf
    Int cnt = StorageUtil.StringListCount(akTarget, "SNBaka.ST.Applied")
    String out = ""
    Int i = 0
    While i < cnt
        String[] p = _EntryParts(StorageUtil.StringListGet(akTarget, "SNBaka.ST.Applied", i))
        If p.Length >= 2 && p[0] != "" && p[1] != ""
            If out != ""
                out = out + "; "
            EndIf
            out = out + p[0] + "/" + p[1]
            String dsc = DeDService.STDescription(p[0], p[1])   ; S326
            If dsc != ""
                out = out + " (" + dsc + ")"
            EndIf
        EndIf
        i += 1
    EndWhile
    Return out
EndFunction

; [REV-178e rider 2] Curated validation for the LLM-NAMED lanes
; (CommandTattoo / MarkPlayer): honors the LLM's (section, name) when it is
; in-cache, NON-event, and body-compatible; degrades to a random wearable
; name within the named section when the section survives but the name does
; not; degrades to a random global curated candidate otherwise. Reason-coded
; refuses: [nopacks] (nothing discovered) / [noeligible] (nothing non-event
; body-compatible). Replaces raw ValidatePick on these lanes.
String[] Function ValidatePickCurated(Actor akTarget, String asSection, String asName, String asMethod = "voluntary") Global
    String[] out = Utility.CreateStringArray(2, "")
    String[] sections = GetSections()
    If sections.Length == 0
        Debug.Trace("[SNBaka.ST] ValidatePickCurated: REFUSED [nopacks] - no sections discovered -- REV-178e")
        Return out
    EndIf
    Bool secOK = asSection != "" && sections.Find(asSection) >= 0
    If secOK && !_PackEligible(asSection, asMethod)
        Debug.Trace("[SNBaka.ST] ValidatePickCurated: named section '" + asSection + "' is off for the " + asMethod + " method or filed as makeup - curated fallback -- T1")
        secOK = False
    EndIf
    If secOK
        String[] names = GetSetNames(asSection)
        If asName != "" && names.Find(asName) >= 0
            If _WearableBy(akTarget, asSection, asName)
                out[0] = asSection
                out[1] = asName
                Return out
            EndIf
            Debug.Trace("[SNBaka.ST] ValidatePickCurated: named '" + asName + "' (" + asSection + ") fails body-compat - in-section curated degrade (curate-before-pick) -- REV-178e")
        EndIf
        ; Degrade within the named section: wearable names only.
        Int cnt = 0
        Int i = 0
        While i < names.Length
            If _WearableBy(akTarget, asSection, names[i])
                cnt += 1
            EndIf
            i += 1
        EndWhile
        If cnt > 0
            Int want = Utility.RandomInt(1, cnt)
            Int seen = 0
            i = 0
            While i < names.Length
                If _WearableBy(akTarget, asSection, names[i])
                    seen += 1
                    If seen == want
                        out[0] = asSection
                        out[1] = names[i]
                        Return out
                    EndIf
                EndIf
                i += 1
            EndWhile
        EndIf
        Debug.Trace("[SNBaka.ST] ValidatePickCurated: no wearable entry in named section '" + asSection + "' - global curated fallback -- REV-178e")
    ElseIf asSection != ""
        Debug.Trace("[SNBaka.ST] ValidatePickCurated: named section '" + asSection + "' not in cache - global curated fallback -- REV-178e")
    EndIf
    String[] cands = _CuratedCandidates(akTarget, asMethod)
    If cands.Length == 0
        Debug.Trace("[SNBaka.ST] ValidatePickCurated: REFUSED [noeligible] - no non-event body-compatible entry -- REV-178e")
        Return out
    EndIf
    String pick = cands[Utility.RandomInt(0, cands.Length - 1)]
    Int sep = StringUtil.Find(pick, "|")
    out[0] = StringUtil.Substring(pick, 0, sep)
    out[1] = StringUtil.Substring(pick, sep + 1)
    Return out
EndFunction

; ------------------------------------------------------------------
; SET PICKING (PrismaUI SNSlaveTats_Menu, REV-72 Task 3)
; ------------------------------------------------------------------
; The cache groups tattoos as cache -> domain("default") -> area -> section, and one
; section can span several areas (e.g. face + body entries of the same pack section).
; Enumeration therefore unions across areas.
;
; REV-76-b ? SECTION-NODE SHAPE (SE vs NG, the REV-77 discovery root cause):
;   SE 1.3.x: the section node is a JMap KEYED BY TATTOO NAME (names = map keys).
;   NG 0.8.x: the section node is a JArray OF ENTRY OBJECTS; each entry JMap carries
;   "name" (and "section") as values ? cf. NG's own SlaveTatsMCMMenu.psc _setup_sections.
;   GetSetNames dispatches on JValue.isArray/JValue.isMap so both frameworks enumerate
;   (the dual-flavor install is the worst case and must work). GetSections and
;   _EnumerateSections need no dispatch: they walk area-map KEYS only, identical shape
;   in both frameworks (proven by the healthy "18 sections discovered" count under NG).
; ------------------------------------------------------------------

; Unique section names discovered in the current cache (deduped across areas).
; Returns an empty array when SlaveTats is absent or the cache is empty.
String[] Function GetSections() Global
    String[] result = Utility.CreateStringArray(0)
    If !Installed()
        Return result
    EndIf
    ; S316: the native pack index (read from the pack files) answers first; the cache walk below is
    ; the fallback when the native scan finds nothing (e.g. an unusual install layout).
    String[] nat = DeDService.STSections()
    If nat.Length > 0
        Return nat
    EndIf
    Int cache = SlaveTats.acquire_cache()
    If cache == 0
        Return result
    EndIf
    Int dom = JMap.getObj(cache, "default")
    If dom != 0
        String[] areas = JMap.allKeysPArray(dom)
        Int a = 0
        While a < areas.Length
            Int area = JMap.getObj(dom, areas[a])
            If area != 0
                String[] secs = JMap.allKeysPArray(area)
                Int s = 0
                While s < secs.Length
                    If result.Find(secs[s]) < 0
                        result = PapyrusUtil.PushString(result, secs[s])
                    EndIf
                    s += 1
                EndWhile
            EndIf
            a += 1
        EndWhile
    EndIf
    SlaveTats.release_cache()
    ; REV-79 menu-path sentinel (?5): GetSections was one of the four silent functions
    ; on the picker path ? the ?80 diagnosis had to infer its health from side effects.
    Debug.Trace("[SNBaka.ST] GetSections: " + result.Length + " sections")
    Return result
EndFunction

; Build the SNSlaveTats_Menu JSON payload: current chosen sets + every discovered
; section with its tattoo names. Capped (60 sections / 30 names) so the JS payload
; stays sane for big installs; escaping is minimal (| and quotes are not expected in
; SlaveTats section/name keys). REV-79: payload carries "disc"/"emit" counts so the
; view's empty state can distinguish NOTHING-DISCOVERED from DISCOVERED-BUT-DROPPED
; (the ?80 UX lie), and the build itself traces the sections/listed/dropped triple.
String Function BuildMenuJSON() Global
    Actor p = Game.GetPlayer()
    String curSpank = StorageUtil.GetStringValue(p, "SNBaka.ST.SpankSetSection", "") + "|" + StorageUtil.GetStringValue(p, "SNBaka.ST.SpankSetName", "")
    String curDef   = StorageUtil.GetStringValue(p, "SNBaka.ST.DefeatSetSection", "") + "|" + StorageUtil.GetStringValue(p, "SNBaka.ST.DefeatSetName", "")
    String curEsc   = StorageUtil.GetStringValue(p, "SNBaka.ST.EscalationSetSection", "") + "|" + StorageUtil.GetStringValue(p, "SNBaka.ST.EscalationSetName", "")
    String json = "{\"spank\":\"" + curSpank + "\",\"defeat\":\"" + curDef + "\",\"escalation\":\"" + curEsc + "\",\"sections\":["
    String[] sections = GetSections()
    Int s = 0
    Int emitted = 0
    While s < sections.Length && emitted < 60
        String[] names = GetSetNames(sections[s])
        If names.Length > 0
            If emitted > 0
                json += ","
            EndIf
            json += "{\"n\":\"" + sections[s] + "\",\"t\":["
            Int n = 0
            Int nEmitted = 0
            While n < names.Length && nEmitted < 30
                If nEmitted > 0
                    json += ","
                EndIf
                json += "\"" + names[n] + "\""
                nEmitted += 1
                n += 1
            EndWhile
            json += "]}"
            emitted += 1
        EndIf
        s += 1
    EndWhile
    json += "]"
    ; REV-79 counted empty-state: the view gets discovery-vs-listed counts so it can
    ; tell "nothing discovered" from "discovered but dropped at render" (?80 UX lie).
    json += ",\"disc\":" + sections.Length + ",\"emit\":" + emitted + "}"
    Debug.Trace("[SNBaka.ST] BuildMenuJSON: sections=" + sections.Length + " listed=" + emitted + " dropped=" + (sections.Length - emitted))
    Return json
EndFunction

; Open the PrismaUI SlaveTats set-picker (SNSlaveTats_Menu view). The pick comes
; back through the DLL to the motherboard's _ST_MenuChoice(slot, section, name).
; Slot picks ("spank"/"defeat"/"escalation") land in SetChoice; the actor-bound picker
; mode (downed-menu Apply Tattoo) uses picker JSON and PickerChoice instead.
Function OpenSetMenu() Global
    If !Installed()
        Debug.Notification("SlaveTats is not installed - nothing to pick from.")
        Return
    EndIf
    RefreshPacks()
    ; REV-79 menu-path sentinel (?5): OpenSetMenu was silent on the MCM path.
    Debug.Trace("[SNBaka.ST] Picker: open path=MCM sections=" + StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.SectionCount", -1))
    ; S457 L4: the module's own picker view, opened by DeDService (picks come back to ViewPick).
    If !DeDService.OpenModuleView("slavetats", "picker", "snbaka_open_slavetats", BuildMenuJSON(), True)
        Debug.Trace("[DeD_ST] set menu: the picker view is not available -- S457 L4")
        Debug.Notification("SlaveTats menu: Magelight UI / DeD menus not ready.")
        Return
    EndIf
    ; REV-85c ?5 rider (picker defect, view-render class): the REV-79 sentinel fires
    ; BEFORE the show call, so the log could not distinguish "show issued" from
    ; "view actually became visible" ? a silently-dead view leg (the stale-DLL case)
    ; logs healthy. This POST-show trace is issued right after the bridge call; it
    ; proves the script leg ran to completion, and pairs with the DLL's own SKSE-log
    ; error line when the view cannot be created/shown (check skse64.log on defect).
    Debug.Trace("[SNBaka.ST] Picker: show issued path=MCM (post-call)")
EndFunction

; ------------------------------------------------------------------
; REV-74 rider 1 ? ACTOR-BOUND PICKER (service tattoo.picker)
; ------------------------------------------------------------------
; Service entry point the motherboard's downed menu calls (choice 8). Opens the SAME
; SNSlaveTats_Menu view in "picker" mode: the pick is applied immediately to the bound
; actor instead of stored in an MCM slot. Absence-handling is here, not in the host:
; no SlaveTats -> empty-state copy ("SlaveTats is not installed") with a Cancel button,
; per ruling ?B (the host's button is an unconditional affordance; the service owns the
; empty state).
; ------------------------------------------------------------------
; The actor the picker is currently bound to (None when no picker session is open).
; Stored player-keyed, NOT in script state ? the module is recordless/Globals-only.
Actor Function _PickerTarget() Global
    Return StorageUtil.GetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None) as Actor
EndFunction

; [REV-178e rider 3 / S249] availability probe for the actor-bound picker
; (the player-initiated CommandTattoo panel route). True only when the
; picker could actually open (SlaveTats installed + PrismaUI/DLL ready) --
; callers degrade to their auto-apply leg when False.
Bool Function PickerAvailable() Global
    Return Installed() && (DeDService.PanelAvailable() || DeDService.PanelModuleInstalled("slavetats"))   ; S457 L4
EndFunction

Function OpenPickerFor(Actor akTarget, Actor akCaster = None) Global
    If !akTarget
        Return
    EndIf
    If !Installed()
        ; Empty-state picker (ruling ?B): open the view with zero sections so the
        ; player sees WHY there is nothing to pick, then cancel out. The ?7-gated copy
        ; lives in the view's no-sections branch.
        Debug.Notification("SlaveTats is not installed - nothing to pick from.")
        Return
    EndIf
    StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", akTarget)
    ; Leg 5: with the combined panel the section rescans on open itself (ScanPacks); only the
    ; Phase 1 picker view still needs the refresh here.
    If !(DeDService.PanelAvailable() && DeDService.PanelModuleInstalled("slavetats"))
        RefreshPacks()
    EndIf
    ; REV-79 menu-path sentinel (?5): OpenPickerFor was silent on the event path.
    Debug.Trace("[SNBaka.ST] Picker: open path=event sections=" + StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.SectionCount", -1))
    ; S457 L4: the panel's SlaveTats section in picker mode, else the module's own picker view (both through DeDService).
    Bool opened = False
    If DeDService.PanelAvailable() && DeDService.PanelModuleInstalled("slavetats")
        opened = DeDService.OpenPanelAtMode("slavetats", "tattoo", "picker", akTarget)
    EndIf
    If !opened
        opened = DeDService.OpenModuleView("slavetats", "picker", "snbaka_open_slavetats", BuildPickerJSON(akTarget), True)
    EndIf
    Debug.Trace("[DeD_ST] picker for " + akTarget.GetDisplayName() + " opened=" + opened + " -- S457 L4")
    If !opened
        StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None)
        Debug.Notification("SlaveTats menu: Magelight UI / DeD menus not ready.")
        Return
    EndIf
    ; REV-85c ?5 rider (picker defect): POST-show trace, same as the MCM path ?
    ; proves the event leg ran to the bridge call (see OpenSetMenu note above).
    Debug.Trace("[SNBaka.ST] Picker: show issued path=event (post-call)")
EndFunction

; Picker-mode JSON: same section/name enumeration as BuildMenuJSON, plus the mode +
; bound-actor display name the JS uses to label the confirm row.
String Function BuildPickerJSON(Actor akTarget) Global
    String json = BuildMenuJSON()
    ; Splice "mode":"picker","target":"<name>" after the opening brace.
    Int openLen = 1
    json = "{\"mode\":\"picker\",\"tid\":" + akTarget.GetFormID() + ",\"target\":\"" + akTarget.GetDisplayName() + "\"," + StringUtil.Substring(json, openLen, StringUtil.GetLength(json) - openLen)
    Return json
EndFunction

; Picker-mode dispatch (motherboard _ST_MenuChoice slot=="picker"): asSection/asName are
; the picked pair ? asName may carry "|loc|color" subfields from the picker grid. Applies
; IMMEDIATELY to the bound actor, then clears the binding.
Function PickerChoice(String asSection, String asName) Global
    Actor target = _PickerTarget()
    StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None)
    If !target
        Return
    EndIf
    If asSection == "" || asName == ""
        Return    ; cancelled / cleared ? nothing applied
    EndIf
    String name = asName
    Int color = -1
    Int sep = StringUtil.Find(asName, "|")
    If sep > 0
        ; The JS appends the chosen swatch as ONE subfield: "name|hex" (pack default =
        ; no subfield). Location is pack-fixed and display-only (schema verdict ? we do
        ; not invent location options).
        name = StringUtil.Substring(asName, 0, sep)
        color = _HexToInt(StringUtil.Substring(asName, sep + 1))
    EndIf
    ApplyTattoo(target, asSection, name, color, True, "picker")
EndFunction

; Store one slot's pick ("spank"/"defeat"/"escalation"). Empty section/name clears
; the slot. Called from SkyrimNet_BakaIntegration._ST_MenuChoice (DLL dispatch).
; REV-74: the MCM-mode picker sends the chosen color as a "|hex" subfield on asName ?
; split it off: name is stored bare, the color lands in the per-channel color key
; (SNBaka.ST.<Slot>SetColor; -1 = "Default" -> module-wide DefaultColor at apply time).
Function SetChoice(String asSlot, String asSection, String asName) Global
    Actor p = Game.GetPlayer()
    Int color = -1
    Int sep = StringUtil.Find(asName, "|")
    If sep > 0
        color = _HexToInt(StringUtil.Substring(asName, sep + 1))
        asName = StringUtil.Substring(asName, 0, sep)
    EndIf
    If asSlot == "spank"
        StorageUtil.SetStringValue(p, "SNBaka.ST.SpankSetSection", asSection)
        StorageUtil.SetStringValue(p, "SNBaka.ST.SpankSetName", asName)
        StorageUtil.SetIntValue(p, "SNBaka.ST.SpankSetColor", color)
    ElseIf asSlot == "defeat"
        StorageUtil.SetStringValue(p, "SNBaka.ST.DefeatSetSection", asSection)
        StorageUtil.SetStringValue(p, "SNBaka.ST.DefeatSetName", asName)
        StorageUtil.SetIntValue(p, "SNBaka.ST.DefeatSetColor", color)
    ElseIf asSlot == "escalation"
        StorageUtil.SetStringValue(p, "SNBaka.ST.EscalationSetSection", asSection)
        StorageUtil.SetStringValue(p, "SNBaka.ST.EscalationSetName", asName)
        StorageUtil.SetIntValue(p, "SNBaka.ST.EscalationSetColor", color)
    Else
        Return
    EndIf
    If asSection == "" || asName == ""
        Debug.Notification("SlaveTats: " + asSlot + " set cleared.")
    Else
        Debug.Notification("SlaveTats: " + asSlot + " set = " + asSection + " | " + asName)
    EndIf
EndFunction

; Tattoo names inside one section (unioned across all areas that carry it).
String[] Function GetSetNames(String asSection) Global
    String[] result = Utility.CreateStringArray(0)
    ; REV-79: shape sentinel for the exit trace below -- "none" = section not found.
    String shp = "none"
    If !Installed() || asSection == ""
        Return result
    EndIf
    ; S316: native pack index first (see GetSections).
    String[] nat = DeDService.STNames(asSection)
    If nat.Length > 0
        Return nat
    EndIf
    Int cache = SlaveTats.acquire_cache()
    If cache == 0
        Return result
    EndIf
    Int dom = JMap.getObj(cache, "default")
    If dom != 0
        String[] areas = JMap.allKeysPArray(dom)
        Int a = 0
        While a < areas.Length
            Int area = JMap.getObj(dom, areas[a])
            If area != 0
                Int sec = JMap.getObj(area, asSection)
                If sec != 0
                    shp = "map"
                    If JValue.isArray(sec)
                        shp = "array"
                        ; NG 0.8.x shape: JArray of entry objects; the name is a VALUE
                        ; ("name" key) on each entry, not a map key. getObj on a
                        ; non-container entry returns 0 -> getStr yields "" -> skipped.
                        Int c = JArray.count(sec)
                        Int n = 0
                        While n < c
                            ; REV-79 arity fix (?80 root cause): 3-arg call ? the installed
                            ; JContainers native is getObj(object, index, default=0); the old
                            ; 2-arg call aborted to None on every entry read (294 errors).
                            String nm = JMap.getStr(JArray.getObj(sec, n, 0), "name")
                            If nm != "" && result.Find(nm) < 0
                                result = PapyrusUtil.PushString(result, nm)
                            EndIf
                            n += 1
                        EndWhile
                    Else
                        ; SE 1.3.x shape: JMap keyed by tattoo name (legacy path).
                        String[] names = JMap.allKeysPArray(sec)
                        Int n = 0
                        While n < names.Length
                            If result.Find(names[n]) < 0
                                result = PapyrusUtil.PushString(result, names[n])
                            EndIf
                            n += 1
                        EndWhile
                    EndIf
                EndIf
            EndIf
            a += 1
        EndWhile
    EndIf
    SlaveTats.release_cache()
    ; REV-79 menu-path sentinel (?5, per ?80 spec): one line per section call ?
    ; shape names which enumeration branch ran; count is the unioned result.
    Debug.Trace("[SNBaka.ST] GetSetNames: " + asSection + " shape=" + shp + " count=" + result.Length)
    Return result
EndFunction
; ------------------------------------------------------------------
; REV-157 - PROMPT-LAYER EXTENSION (the cum-v2 mold applied to tattoos)
; ------------------------------------------------------------------
; Two module-owned decorators (registered at arm, the 0175/132b class):
;   get_ded_marks(actor)       bio-lane FACTS (the 0175 mold): visible
;                              marks ONLY (the REV-150 cascade layer-1
;                              truth, the user's visible-only ruling);
;                              the self/other split; location + section
;                              + name carried per visible mark. Covered
;                              marks render nothing.
;   get_ded_marks_any(actor)   disposition-lane eligibility (the 132b
;                              minimal any/nearest class).
; NULL CONTRACT (the REV-133 discipline): every absent-framework state
;                              returns well-formed JSON - SlaveTats
;                              absent, no marks anywhere, nothing
;                              visible, empty scan all read as
;                              {"present": false} / {"any": false}; no
;                              read can surface null.
; ------------------------------------------------------------------
; The first visible mark on an actor as a facts string
; "section|name|area", or "" when nothing visible (the _FirstVisibleMark
; truth, reused as the single-fact projection).
String Function _DedFirstVisibleMark(Actor akTarget) Global
    Return _FirstVisibleMark(akTarget)
EndFunction

; All visible marks on an actor, any source, as a facts string
; "section|name|area" joined by "~", or "" when nothing visible. Truth
; identical to _FirstVisibleMark (the REV-150 layer-1 cascade; layers
; 2/3 named-gap, no re-attempting): query_applied_tattoos enumerates
; module-owned AND foreign marks; an entry is visible when its area's
; coverage slot is unworn. Pool pattern per the installed-source
; convention (its own pool name, cleaned wholesale every call).
String Function _DedAllVisibleMarks(Actor akTarget) Global
    String out = ""
    If !akTarget || !Installed()
        Return out
    EndIf
    Int matches = JValue.addToPool(JArray.object(), "SNBaka-ST-DedMarksQuery")
    Bool qErr = SlaveTats.query_applied_tattoos(akTarget, 0, matches)
    If qErr
        Debug.Trace("[SNBaka.ST] _DedAllVisibleMarks: query_applied_tattoos error on " + akTarget.GetDisplayName() + " - treated as no marks (REV-157)")
    Else
        Int n = JArray.count(matches)
        Int i = 0
        Int nOut = 0
        While i < n
            Int e = JArray.getObj(matches, i)
            String area = JMap.getStr(e, "area")
            If area == ""
                area = "Body"    ; unknown area - body-class default, coarse (the _FirstVisibleMark convention)
            EndIf
            If akTarget.GetWornForm(_AreaSlotMask(area)) == None
                ; REV-185: spank-makeup marks are invisible to the bio-lane
                ; facts too (get_ded_marks); reserved to the spank trigger.
                If !_SectionIsSpankMakeup(JMap.getStr(e, "section"))
                    If nOut > 0
                        out = out + "~"
                    EndIf
                    out = out + JMap.getStr(e, "section") + "|" + JMap.getStr(e, "name") + "|" + area
                    nOut += 1
                EndIf
            EndIf
            i += 1
        EndWhile
    EndIf
    JValue.cleanPool("SNBaka-ST-DedMarksQuery")
    Return out
EndFunction

; S459 (a user: "VM overstressed", 123 calls hung on IsDead in GetDedMarks): the OTHER branch of get_ded_marks and
; get_ded_marks_any used to walk every loaded actor with frame-synced calls on every bio render. One scan of the
; subject's cell now serves every render in that cell for 10 s (the subject's own marks stay fresh per render), and
; only one scan runs at a time: a call that finds one running uses the last result (or none). The cell's living
; adults come from one native call (DeDService.STCellPeers). Kept: SNBaka.ST.Peer.* on None.
Function _PeerScan(Actor akSubject) Global
    Cell c = akSubject.GetParentCell()
    If !c
        Return
    EndIf
    Float now = Utility.GetCurrentRealTime()
    Float at = StorageUtil.GetFloatValue(None, "SNBaka.ST.Peer.RT", -1000.0)
    If at > now
        at = -1000.0    ; a stamp from an earlier game session
    EndIf
    If StorageUtil.GetFormValue(None, "SNBaka.ST.Peer.Cell") == c && now - at < 10.0
        Return
    EndIf
    Float busy = StorageUtil.GetFloatValue(None, "SNBaka.ST.Peer.Busy", -1000.0)
    If busy <= now && now - busy < 30.0
        Debug.Trace("[SNBaka.ST] marks scan already running - this call uses the last result (S459)")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.ST.Peer.Busy", now)
    Actor[] peers = DeDService.STCellPeers(akSubject)
    Actor fAll = None
    String mAll = ""
    Actor fAny = None
    Int n = 0
    If peers
        n = peers.Length
    EndIf
    Int i = 0
    While i < n && (!fAll || !fAny)
        Actor a = peers[i]
        If a
            If !fAll
                String m = _DedAllVisibleMarks(a)
                If m != ""
                    fAll = a
                    mAll = m
                EndIf
            EndIf
            If !fAny && _DedFirstVisibleMark(a) != ""
                fAny = a
            EndIf
        EndIf
        i += 1
    EndWhile
    StorageUtil.SetFormValue(None, "SNBaka.ST.Peer.Cell", c)
    If fAll
        StorageUtil.SetFormValue(None, "SNBaka.ST.Peer.All", fAll)
        StorageUtil.SetStringValue(None, "SNBaka.ST.Peer.AllName", fAll.GetDisplayName())
    Else
        StorageUtil.UnsetFormValue(None, "SNBaka.ST.Peer.All")
        StorageUtil.UnsetStringValue(None, "SNBaka.ST.Peer.AllName")
    EndIf
    StorageUtil.SetStringValue(None, "SNBaka.ST.Peer.AllMarks", mAll)
    If fAny
        StorageUtil.SetFormValue(None, "SNBaka.ST.Peer.Any", fAny)
        StorageUtil.SetStringValue(None, "SNBaka.ST.Peer.AnyName", fAny.GetDisplayName())
    Else
        StorageUtil.UnsetFormValue(None, "SNBaka.ST.Peer.Any")
        StorageUtil.UnsetStringValue(None, "SNBaka.ST.Peer.AnyName")
    EndIf
    StorageUtil.SetFloatValue(None, "SNBaka.ST.Peer.RT", Utility.GetCurrentRealTime())
    StorageUtil.UnsetFloatValue(None, "SNBaka.ST.Peer.Busy")
    Debug.Trace("[SNBaka.ST] marks scan: " + n + " in the cell, " + (Utility.GetCurrentRealTime() - now) + " s, first marked " + fAll + " / " + fAny + " (S459)")
EndFunction

; get_ded_marks: bio-lane facts for the subject. SELF branch: the
; subject's own visible marks. OTHER branch: visible marks on actors
; in the subject's cell. SlaveTats absent / nothing visible ->
; {"present": false}. Speaker/target rule compliant by construction
; (the subject is always the actor in scope).
String Function GetDedMarks(Actor akActor) Global
    If !akActor || !Installed()
        Return "{\"present\": false}"
    EndIf
    ; SELF: the subject's own visible marks
    String selfMarks = _DedAllVisibleMarks(akActor)
    If selfMarks != ""
        String[] sm = StringUtil.Split(selfMarks, "~")
        Int i = 0
        String out = "{\"present\": true, \"self\": true, \"marks\": ["
        While i < sm.Length
            String[] p = StringUtil.Split(sm[i], "|")
            out += "{\"section\": \"" + p[0] + "\", \"name\": \"" + p[1] + "\", \"area\": \"" + p[2] + "\", \"description\": \"" + _JEsc(DescriptionOfWorn(p[0], p[1])) + "\"}"
            If i < sm.Length - 1
                out += ","
            EndIf
            i += 1
        EndWhile
        Return out + "]}"
    EndIf
    ; OTHER: visible marks on actors in the subject's cell
    If !akActor.GetParentCell()
        Return "{\"present\": false}"
    EndIf
    ; S459: one cached scan per cell (_PeerScan), no per-actor walk here
    _PeerScan(akActor)
    If StorageUtil.GetFormValue(None, "SNBaka.ST.Peer.Cell") != akActor.GetParentCell()
        Return "{\"present\": false}"
    EndIf
    Form pf = StorageUtil.GetFormValue(None, "SNBaka.ST.Peer.All")
    String pm = StorageUtil.GetStringValue(None, "SNBaka.ST.Peer.AllMarks", "")
    If !pf || pf == akActor || pm == ""
        Return "{\"present\": false}"
    EndIf
    String pn = StorageUtil.GetStringValue(None, "SNBaka.ST.Peer.AllName", "")
    If pn == ""
        pn = "the marked person"
    EndIf
    String[] parts = StringUtil.Split(pm, "~")
    Int j = 0
    String pout = "{\"present\": true, \"self\": false, \"wearer\": \"" + pn + "\", \"marks\": ["
    While j < parts.Length
        String[] q = StringUtil.Split(parts[j], "|")
        pout += "{\"section\": \"" + q[0] + "\", \"name\": \"" + q[1] + "\", \"area\": \"" + q[2] + "\", \"description\": \"" + _JEsc(DescriptionOfWorn(q[0], q[1])) + "\"}"
        If j < parts.Length - 1
            pout += ","
        EndIf
        j += 1
    EndWhile
    Return pout + "]}"
EndFunction

; get_ded_marks_any: the witness-eligibility read (the 132b minimal
; class). Any actor with a VISIBLE mark in the observer's cell (or the
; observer themself) -> {"any": true, "nearest": "<name>"}; else
; {"any": false}.
String Function GetDedMarksAny(Actor akObserver) Global
    If !akObserver || !Installed()
        Return "{\"any\": false}"
    EndIf
    If _DedFirstVisibleMark(akObserver) != ""
        String selfNm = akObserver.GetDisplayName()
        If selfNm == ""
            selfNm = "the marked person"
        EndIf
        Return "{\"any\": true, \"nearest\": \"" + selfNm + "\"}"
    EndIf
    If !akObserver.GetParentCell()
        Return "{\"any\": false}"
    EndIf
    ; S459: one cached scan per cell (_PeerScan), no per-actor walk here
    _PeerScan(akObserver)
    If StorageUtil.GetFormValue(None, "SNBaka.ST.Peer.Cell") != akObserver.GetParentCell()
        Return "{\"any\": false}"
    EndIf
    Form pf = StorageUtil.GetFormValue(None, "SNBaka.ST.Peer.Any")
    If !pf || pf == akObserver
        Return "{\"any\": false}"
    EndIf
    String nearest = StorageUtil.GetStringValue(None, "SNBaka.ST.Peer.AnyName", "")
    If nearest == ""
        nearest = "the marked person"
    EndIf
    Return "{\"any\": true, \"nearest\": \"" + nearest + "\"}"
EndFunction

; ------------------------------------------------------------------
; MAGELIGHT PHASE 2 LEG 5 + TATTOO T1 (docs/specs/magelight-phase2-spec.md 5.4 and 6;
; docs/workstreams/tattoo-overhaul.md 6-8)
; ------------------------------------------------------------------
; PACKS = SlaveTats sections. Per-pack settings are keyed by the section name and kept apart
; from SlaveTats' own cache, so they survive a pack being unticked and ticked again:
;   SNBaka.ST.Off.forced / SNBaka.ST.Off.voluntary  StringList  packs switched OFF per method
;     (a list of the disabled ones, so a newly installed pack is ON by default; the spank pack
;     "SkyrimNet Spank" is seeded OFF in both once, D-T2)
;   SNBaka.ST.StyleMakeup / SNBaka.ST.StyleTattoo   StringList  the player's corrections of the
;     name guess (a section whose name holds "makeup" is guessed Makeup, else Tattoo; D-T3)
;   SNBaka.ST.KnownPacks  StringList  the packs seen by the last scan (added/removed log)
;   SNBaka.ST.T1Done      Int         the one-time T1 migration ran
;   SNBaka.ST.P.*         panel session state (tab, pack, design, self, scanned)
; Methods (D-T2): "forced" (a downed target) and "voluntary" (a willing NPC, yourself).
; Tattoo lanes (LLM actions, the forced service) pick only ON packs of their method filed as
; Tattoo; the panel's Makeup tab lists the ON packs filed as Makeup.
; ------------------------------------------------------------------

String Function StyleOf(String asSection) Global
    Actor p = Game.GetPlayer()
    If StorageUtil.StringListFind(p, "SNBaka.ST.StyleMakeup", asSection) >= 0
        Return "makeup"
    EndIf
    If StorageUtil.StringListFind(p, "SNBaka.ST.StyleTattoo", asSection) >= 0
        Return "tattoo"
    EndIf
    If StringUtil.Find(_ToLower(asSection), "makeup") >= 0
        Return "makeup"
    EndIf
    Return "tattoo"
EndFunction

Function SetStyle(String asSection, String asStyle) Global
    Actor p = Game.GetPlayer()
    StorageUtil.StringListRemove(p, "SNBaka.ST.StyleMakeup", asSection, True)
    StorageUtil.StringListRemove(p, "SNBaka.ST.StyleTattoo", asSection, True)
    Bool guessMakeup = StringUtil.Find(_ToLower(asSection), "makeup") >= 0
    If asStyle == "makeup" && !guessMakeup
        StorageUtil.StringListAdd(p, "SNBaka.ST.StyleMakeup", asSection, False)
    ElseIf asStyle == "tattoo" && guessMakeup
        StorageUtil.StringListAdd(p, "SNBaka.ST.StyleTattoo", asSection, False)
    EndIf
    Debug.Trace("[SNBaka.ST][PANEL] pack style: '" + asSection + "' -> " + StyleOf(asSection))
EndFunction

Bool Function PackOn(String asSection, String asMethod) Global
    Return StorageUtil.StringListFind(Game.GetPlayer(), "SNBaka.ST.Off." + asMethod, asSection) < 0
EndFunction

Function SetPackOn(String asSection, String asMethod, Bool abOn) Global
    Actor p = Game.GetPlayer()
    If abOn
        StorageUtil.StringListRemove(p, "SNBaka.ST.Off." + asMethod, asSection, True)
    Else
        StorageUtil.StringListAdd(p, "SNBaka.ST.Off." + asMethod, asSection, False)
    EndIf
    Debug.Trace("[SNBaka.ST][PANEL] pack '" + asSection + "' " + asMethod + " = " + abOn)
EndFunction

; Lane eligibility: never Baka's spank pack (S316: it belongs to the Baka module only), switched on for
; the method, and filed under the lane's style (tattoo lanes "tattoo", makeup lanes "makeup").
Bool Function _PackEligible(String asSection, String asMethod, String asStyle = "tattoo") Global
    Return asSection != "" && !_IsBakaPack(asSection) && PackOn(asSection, asMethod) && StyleOf(asSection) == asStyle
EndFunction

; The spank packs ("SkyrimNet Spank", Baka's own heat marks, and "Spank That Ass", the second spank pack
; shipped with DeD): Baka module only, never listed or picked by the tattoo module (user ruling S316,
; supersedes D-T2's "pickable, off by default"; both ship with the Baka FOMOD option from S317).
Bool Function _IsBakaPack(String asSection) Global
    Return asSection == "SkyrimNet Spank" || asSection == "Spank That Ass"
EndFunction

; Lane -> method (spec 4.1 / D-T2). dialogue (CommandTattoo), self and voluntary are willing;
; llm_action (downed ApplyTattoo), ownership (MarkPlayer), forced and picker-on-downed are forced.
String Function MethodForLane(String asLane) Global
    If asLane == "dialogue" || asLane == "self" || asLane == "voluntary"
        Return "voluntary"
    EndIf
    Return "forced"
EndFunction

; Downed, read from the same soft keys Baka's _IsDownedAny reads (no Baka dependency).
Bool Function _IsDowned(Actor ak) Global
    If !ak
        Return False
    EndIf
    Return StorageUtil.GetIntValue(ak, "SNBaka.OnGround", 0) == 1 || ak.IsBleedingOut() || DeDService.IsDowned(ak)   ; S353: DeDService, not the retired bridge
EndFunction

; One-time T1 migration: the spank pack starts OFF in both methods (D-T2); the three retired
; slot sets and their auto-apply toggles are cleared (D-T1).
Function _T1Migrate() Global
    Actor p = Game.GetPlayer()
    If StorageUtil.GetIntValue(p, "SNBaka.ST.T1Done", 0) == 1
        Return
    EndIf
    StorageUtil.SetIntValue(p, "SNBaka.ST.T1Done", 1)
    String[] slots = new String[3]
    slots[0] = "Spank"
    slots[1] = "Defeat"
    slots[2] = "Escalation"
    Int i = 0
    While i < 3
        StorageUtil.UnsetStringValue(p, "SNBaka.ST." + slots[i] + "SetSection")
        StorageUtil.UnsetStringValue(p, "SNBaka.ST." + slots[i] + "SetName")
        StorageUtil.UnsetIntValue(p, "SNBaka.ST." + slots[i] + "SetColor")
        StorageUtil.UnsetIntValue(p, "SNBaka.ST.ApplyOn" + slots[i])
        i += 1
    EndWhile
    Debug.Trace("[SNBaka.ST] T1 migration: spank/defeat/escalation slot sets cleared (D-T1, D-T2)")
EndFunction

; Rescan the pack folder and log what changed since the last scan. Called on every game load
; (the Baka DLL, kPostLoadGame / kNewGame) and once per panel opening of the tattoo section.
; MO2 fixes the mod list while the game runs, so a load always sees the current set; the
; panel rescan also catches files added by hand mid-session.
Function ScanPacks(String asWhy) Global
    If !Installed()
        Debug.Trace("[SNBaka.ST] pack scan (" + asWhy + "): SlaveTats not installed - skipped")
        Return
    EndIf
    _T1Migrate()
    Float t0 = Utility.GetCurrentRealTime()
    ; S316: the native index (read from the pack files) is what every DeD listing reads. SlaveTats'
    ; own cache (its apply calls read it) is rebuilt only when the pack files changed since the last
    ; rebuild - the slow part on SlaveTats SE.
    Int nNative = DeDService.STScan()
    Bool rebuilt = False
    If DeDService.STCacheStale()
        RefreshPacks()
        DeDService.STCacheBuilt()
        rebuilt = True
    EndIf
    StorageUtil.SetIntValue(Game.GetPlayer(), "SNBaka.ST.SectionCount", nNative)
    String[] now = GetSections()
    Actor p = Game.GetPlayer()
    Int added = 0
    String addedText = ""
    Int i = 0
    While i < now.Length
        If StorageUtil.StringListFind(p, "SNBaka.ST.KnownPacks", now[i]) < 0
            added += 1
            If added <= 12
                addedText += "'" + now[i] + "' "
            EndIf
        EndIf
        i += 1
    EndWhile
    Int removed = 0
    String removedText = ""
    Int known = StorageUtil.StringListCount(p, "SNBaka.ST.KnownPacks")
    i = 0
    While i < known
        String k = StorageUtil.StringListGet(p, "SNBaka.ST.KnownPacks", i)
        If now.Find(k) < 0
            removed += 1
            If removed <= 12
                removedText += "'" + k + "' "
            EndIf
        EndIf
        i += 1
    EndWhile
    StorageUtil.StringListClear(p, "SNBaka.ST.KnownPacks")
    StorageUtil.StringListCopy(p, "SNBaka.ST.KnownPacks", now)
    Float took = Utility.GetCurrentRealTime() - t0
    Debug.Trace("[SNBaka.ST] pack scan (" + asWhy + "): " + now.Length + " packs (native index " + nNative + ", SlaveTats cache rebuilt " + rebuilt + ") in " + took + "s; added " + added + " " + addedText + "; removed " + removed + " " + removedText + "(settings of removed packs are kept)")
EndFunction

; S457 L4: a pick from the module's own picker view, delivered by DeDService's bridge: "slot;section;name"
; (slot "picker" = the actor-bound picker, else an event set slot). "cancel" = no change.
Function ViewPick(String asView, String asPayload) Global
    Debug.Trace("[DeD_ST] view pick " + asView + ": " + asPayload + " -- S457 L4")
    Int a = StringUtil.Find(asPayload, ";")
    If asPayload == "cancel" || a < 0
        StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None)
        Return
    EndIf
    String rest = StringUtil.Substring(asPayload, a + 1)
    Int b = StringUtil.Find(rest, ";")
    If b < 0
        StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None)
        Return
    EndIf
    String slot = StringUtil.Substring(asPayload, 0, a)
    String sec = StringUtil.Substring(rest, 0, b)
    String nm = StringUtil.Substring(rest, b + 1)
    Int c = StringUtil.Find(nm, ";")
    If c >= 0
        nm = StringUtil.Substring(nm, 0, c)
    EndIf
    If slot == "picker"
        PickerChoice(sec, nm)
    Else
        SetChoice(slot, sec, nm)
    EndIf
EndFunction

; S457 L4: the picker view was left without a pick (Escape, toggle key).
Function ViewClosed(String asView) Global
    Debug.Trace("[DeD_ST] view " + asView + " closed without a pick -- S457 L4")
    StorageUtil.SetFormValue(Game.GetPlayer(), "SNBaka.ST.PickerTarget", None)
EndFunction

Function OnGameLoaded() Global
    ; S457 L4: DeDService's bridge calls this on every load (descriptor panelOnLoad); an installed Baka DLL still calls it
    ; as well, so a second call within 10 real seconds is skipped.
    Float now = Utility.GetCurrentRealTime()
    Float last = StorageUtil.GetFloatValue(None, "DeD.ST.LoadScanRT", -100.0)
    If now - last >= 0.0 && now - last < 10.0
        Debug.Trace("[DeD_ST] game loaded: pack scan already ran " + (now - last) + " s ago - skipped -- S457 L4")
        Return
    EndIf
    StorageUtil.SetFloatValue(None, "DeD.ST.LoadScanRT", now)
    Debug.Trace("[SNBaka.ST] game loaded - automatic pack scan (leg 5)")
    _TryOffAll("game load")   ; T2: nothing tried on survives a load
    _Redress("game load")
    ScanPacks("load")
EndFunction

; ------------------------------------------------------------------
; THE SLAVETATS SECTION OF THE COMBINED DeD PANEL (spec 5.4, 17, 18)
; ------------------------------------------------------------------
; DeDService's framework bridge (S457 L4; formerly the Baka DLL) holds the panel handler for "slavetats" and calls PanelMsg for
; every request / action / setting / close; this script answers through DeDService.PanelPush and
; DeDService.PanelSettingResult. Display text is placeholder (register entry 60). ASCII.
; Tabs: tattoo, makeup (pack -> design -> colour adds to the queue), worn (tap to remove; Remove All).
; The queue is applied by the footer Apply button in one go; closing the panel discards it (S316).
; The subject is the panel's target, or the player (no target, or the "Tattoo Self" switch).
; A standing NPC can only be marked after agreeing through CommandTattoo (OpenWillingFor, S316);
; a downed NPC is the Forced method; yourself is always allowed.
; ------------------------------------------------------------------

String Function _JEsc(String s) Global
    If StringUtil.Find(s, "\"") < 0 && StringUtil.Find(s, "\\") < 0 && StringUtil.Find(s, "\n") < 0 && StringUtil.Find(s, "\t") < 0
        Return s
    EndIf
    String o = ""
    Int n = StringUtil.GetLength(s)
    Int i = 0
    While i < n
        String c = StringUtil.GetNthChar(s, i)
        If c == "\"" || c == "\\"
            o += "\\" + c
        ElseIf c == "\n" || c == "\t"   ; S470: a line break or tab inside a JSON string breaks the context
            o += " "
        Else
            o += c
        EndIf
        i += 1
    EndWhile
    Return o
EndFunction

String Function _B(Bool b) Global
    If b
        Return "true"
    EndIf
    Return "false"
EndFunction

String Function _Q(String s) Global
    Return "\"" + _JEsc(s) + "\""
EndFunction

Actor Function _PanelSubject(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    If !akTarget || akTarget == p || StorageUtil.GetIntValue(p, "SNBaka.ST.P.Self", 0) == 1
        Return p
    EndIf
    Return akTarget
EndFunction

String Function _PanelMethod(Actor akSubject) Global
    If akSubject != Game.GetPlayer() && _BoundUnwilling(akSubject)   ; S448d: arms bound, not agreed
        Return "forced"
    EndIf
    If akSubject == Game.GetPlayer() || !_IsDowned(akSubject)
        Return "voluntary"
    EndIf
    Return "forced"
EndFunction

; S448d: arms held by a restraint - a worn Devious Devices arm restraint (the DeD Defeat restraint keywords, looked up by name:
; no DD dependency) or a DeD restraint (Tie up). They cannot stop a tattoo.
Bool Function _ArmsBound(Actor ak) Global
    If !ak
        Return False
    EndIf
    If DeDService.IsRestrained(ak)
        Return True
    EndIf
    If StorageUtil.GetIntValue(ak, "SNBaka.Tied", 0) == 1   ; S472: Baka's Tie Up without DeD Defeat's restraint
        Debug.Trace("[SNBaka.ST] S472 " + ak.GetDisplayName() + " is tied (Baka) - bound arms, no agreement needed")
        Return True
    EndIf
    String[] kws = new String[7]
    kws[0] = "zad_DeviousHeavyBondage"
    kws[1] = "zad_DeviousArmbinder"
    kws[2] = "zad_DeviousArmbinderElbow"
    kws[3] = "zad_DeviousYoke"
    kws[4] = "zad_DeviousYokeBB"
    kws[5] = "zad_DeviousStraitJacket"
    kws[6] = "zad_DeviousPetSuit"
    Int i = 0
    While i < kws.Length
        Keyword k = Keyword.GetKeyword(kws[i])
        If k && ak.WornHasKeyword(k)
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

; S448d: a standing NPC with bound arms who has not agreed (and is not downed): the bound-forced route.
Bool Function _BoundUnwilling(Actor ak) Global
    Return ak && ak != Game.GetPlayer() && !_IsDowned(ak) && !_Agreed(ak) && _ArmsBound(ak)
EndFunction

; AgreeTattoo's willing route (S470; was CommandTattoo's): the NPC has agreed (their own action fired, or the S448 ask). The agreement covers one
; sitting: it is used up by Apply and lapses after 5 minutes.
Function OpenWillingFor(Actor akNpc, Actor akCaster = None) Global
    If !akNpc
        Return
    EndIf
    Actor p = Game.GetPlayer()
    StorageUtil.SetFormValue(p, "SNBaka.ST.Agreed", akNpc)
    StorageUtil.SetFloatValue(p, "SNBaka.ST.AgreedAt", Utility.GetCurrentRealTime())
    Debug.Trace("[SNBaka.ST][PANEL] " + akNpc.GetDisplayName() + " agreed to be marked (AgreeTattoo / the ask) - opening the willing menu -- S470")
    ; S448: the DeD menu opens on the NPC's Tattoo tab by itself (the NPC is the subject, not the player).
    StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Self")
    StorageUtil.SetStringValue(p, "SNBaka.ST.P.Tab", "tattoo")
    If DeDService.PanelAvailable() && DeDService.PanelModuleInstalled("slavetats")
        Bool queued = DeDService.OpenPanelAt("slavetats", "tattoo", akNpc)
        Debug.Trace("[SNBaka.ST][PANEL] S448 willing menu: the DeD menu on " + akNpc.GetDisplayName() + "'s Tattoo tab, queued=" + queued)
        If queued
            Return
        EndIf
    EndIf
    Debug.Trace("[SNBaka.ST][PANEL] S448 willing menu: the DeD menu is not available - the old picker")
    OpenPickerFor(akNpc, akCaster)
EndFunction

; ------------------------------------------------------------------
; S448: Ask to tattoo - a standing NPC who has not agreed is asked from the DeD menu; the decision model answers for them.
; ------------------------------------------------------------------
; The FormID as an unsigned decimal (formid_to_uuid in the decision template needs a number; FE / FF ids are negative ints).
String Function _UDec(Int aiId) Global
    Int hi = Math.RightShift(aiId, 16)
    Int lo = Math.LogicalAnd(aiId, 0xFFFF)
    If hi == 0
        Return lo as String
    EndIf
    String out = ""
    While hi > 0 || lo > 0
        Int r = hi % 10
        hi = hi / 10
        Int c = r * 65536 + lo
        lo = c / 10
        If lo >= 65536
            hi += 1
            lo -= 65536
        EndIf
        out = (c % 10) + out
    EndWhile
    Return out
EndFunction

Function _AskToTattoo(Actor akNpc) Global
    If !akNpc
        Return
    EndIf
    Actor p = Game.GetPlayer()
    If StorageUtil.GetFormValue(p, "SNBaka.ST.AskNpc", None) == akNpc && Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(p, "SNBaka.ST.AskAt", 0.0) < 60.0
        Debug.Notification("Still waiting for " + akNpc.GetDisplayName() + "'s answer.")   ; S448 draft (register 137)
        Debug.Trace("[SNBaka.ST] S448 ask to tattoo: already asked " + akNpc.GetDisplayName() + " - waiting")
        Return
    EndIf
    StorageUtil.SetFormValue(p, "SNBaka.ST.AskNpc", akNpc)
    StorageUtil.SetFloatValue(p, "SNBaka.ST.AskAt", Utility.GetCurrentRealTime())
    Int declines = StorageUtil.GetIntValue(akNpc, "SNBaka.ST.AskDeclines", 0)
    Int days = -1
    If declines > 0
        days = (Utility.GetCurrentGameTime() - StorageUtil.GetFloatValue(akNpc, "SNBaka.ST.AskDeclinedAt", 0.0)) as Int
    EndIf
    Int marks = StorageUtil.StringListCount(akNpc, "SNBaka.ST.Applied")
    String ctx = "{\"npcId\":" + _UDec(akNpc.GetFormID()) + ",\"playerId\":20,\"playerName\":" + _Q(p.GetDisplayName()) \
        + ",\"rank\":" + akNpc.GetRelationshipRank(p) + ",\"marks\":" + marks + ",\"declines\":" + declines + ",\"daysSinceDecline\":" + days + "}"
    Debug.Notification("You ask " + akNpc.GetDisplayName() + " whether you may tattoo them.")   ; S448 draft (register 137)
    Quest host = DeDService.ModuleHost("slavetats") as Quest   ; S457: the module's own host (was Baka's quest)
    Int sent = 0
    If host
        sent = SkyrimNetApi.SendCustomDecisionToLLM("ded_slavetats/tattoo_request", ctx, host, "DeD_SlaveTatsHost", "OnTattooAskDecision")
    EndIf
    Debug.Trace("[SNBaka.ST] S448 ask to tattoo SENT=" + sent + " npc=" + akNpc.GetDisplayName() + " ctx=" + ctx)
    If sent != 1
        _AskInConversation(akNpc, "not sent (" + sent + ")")
    EndIf
EndFunction

; No decision model (or it failed): the question is put to the NPC in conversation; a yes comes back through AgreeTattoo (S470)
; (the NPC agreeing opens their tattoo menu).
Function _AskInConversation(Actor akNpc, String asWhy) Global
    Actor p = Game.GetPlayer()
    StorageUtil.UnsetFormValue(p, "SNBaka.ST.AskNpc")
    Debug.Trace("[SNBaka.ST] S448 ask to tattoo FALLBACK (" + asWhy + "): asked in conversation, " + akNpc.GetDisplayName() + " answers through AgreeTattoo")
    SkyrimNetApi.DirectNarration("*" + p.GetDisplayName() + " asks " + akNpc.GetDisplayName() + " whether " + p.GetDisplayName() \
        + " may tattoo them.*", akNpc, p)   ; S448 draft (register 137)
EndFunction

; The decision's answer (from DeD_SlaveTatsHost.OnTattooAskDecision; S457).
Function OnAskAnswer(String asAnswer, String asResultJson, Int aiSuccess) Global
    Actor p = Game.GetPlayer()
    Actor npc = StorageUtil.GetFormValue(p, "SNBaka.ST.AskNpc", None) as Actor
    Debug.Trace("[SNBaka.ST] S448 ask to tattoo ANSWER success=" + aiSuccess + " answer=" + asAnswer + " npc=" + npc + " result=" + asResultJson)
    If !npc
        Return
    EndIf
    If aiSuccess != 1
        _AskInConversation(npc, SkyrimNetApi.GetJsonString(asResultJson, "error", "failed"))
        Return
    EndIf
    String a = _TrimAnswer(asAnswer)
    StorageUtil.UnsetFormValue(p, "SNBaka.ST.AskNpc")
    String pn = p.GetDisplayName()
    String nn = npc.GetDisplayName()
    If a == "accept"
        Debug.Trace("[SNBaka.ST] S448 ask to tattoo ACCEPTED by " + nn + " - opening their tattoo menu")
        SkyrimNetApi.DirectNarration("*" + pn + " asks " + nn + " whether " + pn + " may tattoo them, and " + nn + " agrees.*", npc, p)   ; S448 draft (register 137)
        OpenWillingFor(npc, p)
    ElseIf a == "refuse"
        StorageUtil.SetIntValue(npc, "SNBaka.ST.AskDeclines", StorageUtil.GetIntValue(npc, "SNBaka.ST.AskDeclines", 0) + 1)
        StorageUtil.SetFloatValue(npc, "SNBaka.ST.AskDeclinedAt", Utility.GetCurrentGameTime())
        Debug.Trace("[SNBaka.ST] S448 ask to tattoo REFUSED by " + nn + " (refusals now " + StorageUtil.GetIntValue(npc, "SNBaka.ST.AskDeclines", 0) + ")")
        SkyrimNetApi.DirectNarration("*" + pn + " asks " + nn + " whether " + pn + " may tattoo them, and " + nn + " refuses.*", npc, p)   ; S448 draft (register 137)
        Debug.Notification(nn + " refuses.")   ; S448 draft (register 137)
    Else
        _AskInConversation(npc, "unknown answer '" + a + "'")
    EndIf
EndFunction

; An option key from the decision model, without the whitespace around it (rule 9).
String Function _TrimAnswer(String s) Global
    Int n = StringUtil.GetLength(s)
    Int i = 0
    While i < n && (StringUtil.GetNthChar(s, i) == " " || StringUtil.AsOrd(StringUtil.GetNthChar(s, i)) < 32)
        i += 1
    EndWhile
    Int j = n
    While j > i && (StringUtil.GetNthChar(s, j - 1) == " " || StringUtil.AsOrd(StringUtil.GetNthChar(s, j - 1)) < 32)
        j -= 1
    EndWhile
    If j <= i
        Return ""
    EndIf
    Return StringUtil.Substring(s, i, j - i)
EndFunction

Bool Function _Agreed(Actor akSubject) Global
    Actor p = Game.GetPlayer()
    If StorageUtil.GetFormValue(p, "SNBaka.ST.Agreed", None) != akSubject
        Return False
    EndIf
    Return Utility.GetCurrentRealTime() - StorageUtil.GetFloatValue(p, "SNBaka.ST.AgreedAt", 0.0) < 300.0
EndFunction

; May the player apply to this subject from the panel? Yourself: yes. Downed: yes (Forced).
; Standing NPC: only after agreeing.
Bool Function _MayApply(Actor akSubject) Global
    If akSubject == Game.GetPlayer() || _IsDowned(akSubject)
        Return True
    EndIf
    If _Agreed(akSubject)
        Return True
    EndIf
    If _ArmsBound(akSubject)   ; S448d: they cannot stop you
        Debug.Trace("[SNBaka.ST][PANEL] S448d " + akSubject.GetDisplayName() + " has bound arms - may be tattooed by force")
        Return True
    EndIf
    Return False
EndFunction


; ------------------------------------------------------------------
; T2 (tattoo-overhaul 8, S330): LIVE PREVIEW - try-on, undress, restore
; ------------------------------------------------------------------
; With Phantasm installed (DeDService.PreviewAvailable), the Tattoo / Makeup / Worn tabs carry a live picture of the
; subject (section JSON "preview"). Choosing a design puts it on the body for real (SlaveTats, silent, no events, not
; recorded as applied); choosing a colour swaps it for the coloured one, which stays on as a queued mark; taking a mark
; out of the queue takes it off. Apply takes every tried-on mark off and applies the queue the normal way (events,
; records, descriptions). Closing without Apply, switching the subject, or a game load takes every tried-on mark off.
; A design the subject already wears is never tried on (taking it off again would remove the real one).
; While the preview shows, the subject's worn armour comes off (the "Undress" switch, on by default) and goes back on
; when the panel closes, the switch goes off, or the subject changes. Devious devices (zad_Lockable) and items marked
; SexLabNoStrip stay on. Keys: SNBaka.ST.P.Tried (string list "section|name" on the player), SNBaka.ST.P.TrySubj,
; SNBaka.ST.P.Browse, SNBaka.ST.P.Dressee (forms on the player), SNBaka.ST.P.Undressed (form list on the subject).
Bool Function _PreviewOn() Global
    Return DeDService.PreviewAvailable()
EndFunction

Bool Function _WearsApplied(Actor akSubject, String asSection, String asName) Global
    Int n = StorageUtil.StringListCount(akSubject, "SNBaka.ST.Applied")
    Int i = 0
    While i < n
        String[] parts = _EntryParts(StorageUtil.StringListGet(akSubject, "SNBaka.ST.Applied", i))
        If parts[0] == asSection && parts[1] == asName
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

Bool Function _TryOn(Actor akSubject, String asSection, String asName, Int aiColor) Global
    Actor p = Game.GetPlayer()
    If !akSubject || _WearsApplied(akSubject, asSection, asName)
        Return False
    EndIf
    Actor was = StorageUtil.GetFormValue(p, "SNBaka.ST.P.TrySubj") as Actor
    If was && was != akSubject
        _TryOffAll("subject changed")
    EndIf
    If aiColor < 0
        aiColor = StorageUtil.GetIntValue(p, "SNBaka.ST.DefaultColor", 0)
    EndIf
    Bool ok = SlaveTats.simple_add_tattoo(akSubject, asSection, asName, aiColor, True, True, 1.0)
    If ok
        StorageUtil.SetFormValue(p, "SNBaka.ST.P.TrySubj", akSubject)
        StorageUtil.StringListAdd(p, "SNBaka.ST.P.Tried", asSection + "|" + asName, False)
        DeDService.PreviewRefresh(akSubject)
    EndIf
    Debug.Trace("[SNBaka.ST][PREVIEW] try on '" + asName + "' (" + asSection + ") color=0x" + _IntToHex(aiColor) + " on " + akSubject.GetDisplayName() + " ok=" + ok + " -- S330")
    Return ok
EndFunction

Function _TryOff(String asSection, String asName) Global
    Actor p = Game.GetPlayer()
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.ST.P.TrySubj") as Actor
    Int i = StorageUtil.StringListFind(p, "SNBaka.ST.P.Tried", asSection + "|" + asName)
    If !subj || i < 0
        Return
    EndIf
    StorageUtil.StringListRemoveAt(p, "SNBaka.ST.P.Tried", i)
    SlaveTats.simple_remove_tattoo(subj, asSection, asName, True, True)
    DeDService.PreviewRefresh(subj)
    Debug.Trace("[SNBaka.ST][PREVIEW] took off '" + asName + "' (" + asSection + ") from " + subj.GetDisplayName() + " -- S330")
EndFunction

Function _TryOffAll(String asWhy) Global
    Actor p = Game.GetPlayer()
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.ST.P.TrySubj") as Actor
    Int n = StorageUtil.StringListCount(p, "SNBaka.ST.P.Tried")
    If subj && n > 0
        Int i = 0
        While i < n
            String e = StorageUtil.StringListGet(p, "SNBaka.ST.P.Tried", i)
            Int a = StringUtil.Find(e, "|")
            If a > 0
                SlaveTats.simple_remove_tattoo(subj, StringUtil.Substring(e, 0, a), StringUtil.Substring(e, a + 1), i == n - 1, True)
            EndIf
            i += 1
        EndWhile
        DeDService.PreviewRefresh(subj)
        Debug.Trace("[SNBaka.ST][PREVIEW] took off " + n + " tried-on mark(s) from " + subj.GetDisplayName() + " (" + asWhy + ") -- S330")
    EndIf
    StorageUtil.StringListClear(p, "SNBaka.ST.P.Tried")
    StorageUtil.UnsetFormValue(p, "SNBaka.ST.P.TrySubj")
    StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Browse")
EndFunction

; The design being looked at (before a colour is chosen) is worn in the module's default colour.
Function _BrowseOff() Global
    Actor p = Game.GetPlayer()
    String b = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Browse", "")
    If b == ""
        Return
    EndIf
    StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Browse")
    Int a = StringUtil.Find(b, "|")
    If a > 0
        _TryOff(StringUtil.Substring(b, 0, a), StringUtil.Substring(b, a + 1))
    EndIf
EndFunction

Function _Undress(Actor akSubject) Global
    Actor p = Game.GetPlayer()
    If !akSubject || StorageUtil.GetIntValue(p, "SNBaka.ST.P.NoUndress", 0) == 1
        Return
    EndIf
    Actor was = StorageUtil.GetFormValue(p, "SNBaka.ST.P.Dressee") as Actor
    If was == akSubject
        Return
    EndIf
    If was
        _Redress("subject changed")
    EndIf
    Keyword kDD = Keyword.GetKeyword("zad_Lockable")
    Keyword kNoStrip = Keyword.GetKeyword("SexLabNoStrip")
    StorageUtil.FormListClear(akSubject, "SNBaka.ST.P.Undressed")
    Int n = 0
    Int i = 0
    While i < 32
        Int slot = 30 + i
        If slot != 31 && slot != 41    ; hair and long hair
            Armor a = akSubject.GetWornForm(Math.LeftShift(1, i)) as Armor
            If a && StorageUtil.FormListFind(akSubject, "SNBaka.ST.P.Undressed", a) < 0 && !(kDD && a.HasKeyword(kDD)) && !(kNoStrip && a.HasKeyword(kNoStrip))
                StorageUtil.FormListAdd(akSubject, "SNBaka.ST.P.Undressed", a, False)
                n += 1
            EndIf
        EndIf
        i += 1
    EndWhile
    StorageUtil.SetFormValue(p, "SNBaka.ST.P.Dressee", akSubject)
    ; S331: native, at once (UnequipItem waited for the menu to close: armour in the picture, a flash on exit)
    If n > 0
        DeDService.PreviewDress(akSubject, StorageUtil.FormListToArray(akSubject, "SNBaka.ST.P.Undressed"), False)
    EndIf
    Debug.Trace("[SNBaka.ST][PREVIEW] undressed " + akSubject.GetDisplayName() + " for the preview: " + n + " item(s) off (native, at once) -- S331")
EndFunction

Function _Redress(String asWhy) Global
    Actor p = Game.GetPlayer()
    Actor subj = StorageUtil.GetFormValue(p, "SNBaka.ST.P.Dressee") as Actor
    StorageUtil.UnsetFormValue(p, "SNBaka.ST.P.Dressee")
    If !subj
        Return
    EndIf
    Int n = StorageUtil.FormListCount(subj, "SNBaka.ST.P.Undressed")
    Int back = 0
    Int i = 0
    StorageUtil.FormListClear(subj, "SNBaka.ST.P.Redress")
    While i < n
        Form f = StorageUtil.FormListGet(subj, "SNBaka.ST.P.Undressed", i)
        If f && subj.GetItemCount(f) > 0 && !subj.IsEquipped(f)
            StorageUtil.FormListAdd(subj, "SNBaka.ST.P.Redress", f, False)
            back += 1
        EndIf
        i += 1
    EndWhile
    If back > 0   ; S331: native, at once
        DeDService.PreviewDress(subj, StorageUtil.FormListToArray(subj, "SNBaka.ST.P.Redress"), True)
    EndIf
    StorageUtil.FormListClear(subj, "SNBaka.ST.P.Redress")
    StorageUtil.FormListClear(subj, "SNBaka.ST.P.Undressed")
    Debug.Trace("[SNBaka.ST][PREVIEW] dressed " + subj.GetDisplayName() + " again (" + asWhy + "): " + back + " of " + n + " item(s) back on (native, at once) -- S331")
EndFunction

; The panel shows the preview on these tabs when Phantasm is present and the subject may be marked.
Bool Function _PreviewTab(String asTab) Global
    Return asTab == "tattoo" || asTab == "makeup" || asTab == "worn"
EndFunction

Function _PanelReset() Global
    Actor p = Game.GetPlayer()
    _BrowseOff()   ; T2: the design being looked at comes off when the pick is abandoned
    StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Pack")
    StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Design")
EndFunction

Function PanelMsg(String asKind, String asSection, String asTab, String asPick, String asKey, String asValue, Actor akTarget) Global
    Actor p = Game.GetPlayer()
    String tName = "none"
    If akTarget
        tName = akTarget.GetDisplayName()
    EndIf
    Debug.Trace("[SNBaka.ST][PANEL] " + asKind + " section=" + asSection + " tab=" + asTab + " pick=" + asPick + " key=" + asKey + " target=" + tName)
    If asKind == "closed"
        Int dropped = StorageUtil.StringListCount(p, "SNBaka.ST.P.Queue")
        If dropped > 0
            Debug.Trace("[SNBaka.ST][PANEL] closed without Apply - " + dropped + " queued mark(s) discarded")
        EndIf
        _TryOffAll("closed without Apply")   ; T2 (S330)
        _Redress("panel closed")
        _PanelReset()
        StorageUtil.StringListClear(p, "SNBaka.ST.P.Queue")
        StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Self")
        StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Scanned")
        StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Worn")
        StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.WornF")   ; S382
        Return
    EndIf
    If asKind == "set"
        _PanelSetting(asKey, asValue)
        Return
    EndIf
    If asKind == "req" && asSection == "settings"
        DeDService.PanelPush("slavetats", _PanelSettingsJson())
        Return
    EndIf
    If !Installed()
        DeDService.PanelPush("slavetats", "{\"module\":\"slavetats\",\"section\":\"main\",\"items\":[],\"notice\":{\"title\":\"SlaveTats is not installed\",\"text\":\"Nothing to apply.\"}}")
        Return
    EndIf
    If asKind == "req"
        If StorageUtil.GetIntValue(p, "SNBaka.ST.P.Scanned", 0) == 0
            StorageUtil.SetIntValue(p, "SNBaka.ST.P.Scanned", 1)
            ScanPacks("panel")
        EndIf
        If asTab != "" && asTab != StorageUtil.GetStringValue(p, "SNBaka.ST.P.Tab", "")
            StorageUtil.SetStringValue(p, "SNBaka.ST.P.Tab", asTab)
            _PanelReset()
            StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Worn")
            StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.WornF")   ; S382
        EndIf
    ElseIf asKind == "act"
        Actor subj = _PanelSubject(akTarget)
        If asPick == "__back" && StorageUtil.GetStringValue(p, "SNBaka.ST.P.WornF", "") != ""   ; S382
            StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.WornF")
        ElseIf asPick == "__back" && StorageUtil.GetIntValue(p, "SNBaka.ST.P.Worn", -1) >= 0
            StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Worn")
        ElseIf StringUtil.Find(asPick, "wornf:") == 0   ; S382: another mod's mark, picked by its place in the fresh list
            String fj = _WornForeignJoined(subj)
            Int fpick = StringUtil.Substring(asPick, 6) as Int
            If fj != ""
                String[] fa = StringUtil.Split(fj, "~")
                If fpick >= 0 && fpick < fa.Length
                    StorageUtil.SetStringValue(p, "SNBaka.ST.P.WornF", fa[fpick])
                    StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Worn")
                    Debug.Trace("[SNBaka.ST][PANEL] Worn: another mod's mark opened (" + fa[fpick] + ") -- S382")
                EndIf
            EndIf
        ElseIf StringUtil.Find(asPick, "worn:") == 0
            StorageUtil.SetIntValue(p, "SNBaka.ST.P.Worn", StringUtil.Substring(asPick, 5) as Int)
        ElseIf StringUtil.Find(asPick, "desc|") == 0
            Debug.Trace("[SNBaka.ST][PANEL] description saved (" + asPick + ")")   ; stored by the Baka DLL before this call
            _DescQueueDropKey(StringUtil.Substring(asPick, 5))
        ElseIf StringUtil.Find(asPick, "dskip:") == 0
            Int di = StringUtil.Substring(asPick, 6) as Int
            String de = StorageUtil.StringListGet(None, "SNBaka.ST.DescQueue", di)
            Int db = StringUtil.Find(de, "|")
            If db > 0
                DeDService.STSkipDescription(StringUtil.Substring(de, 0, db), StringUtil.Substring(de, db + 1))
            EndIf
            StorageUtil.StringListRemoveAt(None, "SNBaka.ST.DescQueue", di)
        ElseIf asPick == "dskipall"
            Int dn = StorageUtil.StringListCount(None, "SNBaka.ST.DescQueue")
            Int dk = 0
            While dk < dn
                String se = StorageUtil.StringListGet(None, "SNBaka.ST.DescQueue", dk)
                Int sb = StringUtil.Find(se, "|")
                If sb > 0
                    DeDService.STSkipDescription(StringUtil.Substring(se, 0, sb), StringUtil.Substring(se, sb + 1))
                EndIf
                dk += 1
            EndWhile
            StorageUtil.StringListClear(None, "SNBaka.ST.DescQueue")
            StorageUtil.SetStringValue(p, "SNBaka.ST.P.Tab", "tattoo")
        ElseIf asPick == "ask"   ; S448: Ask to tattoo (not a stay action: the panel has closed)
            _TryOffAll("closed")
            _Redress("panel closed")
            _AskToTattoo(subj)
            Return
        ElseIf asPick == "ddone"
            _TryOffAll("closed")   ; T2: not a stay action, the panel has closed
            _Redress("panel closed")
            Return    ; not a stay action: the panel has closed; unanswered requests stay queued
        ElseIf asPick == "__back"
            If StorageUtil.GetStringValue(p, "SNBaka.ST.P.Design", "") != ""
                _BrowseOff()   ; T2
                StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Design")
            Else
                StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Pack")
            EndIf
        ElseIf asPick == "undress"   ; T2: the preview's Undress switch
            StorageUtil.SetIntValue(p, "SNBaka.ST.P.NoUndress", 1 - StorageUtil.GetIntValue(p, "SNBaka.ST.P.NoUndress", 0))
            If StorageUtil.GetIntValue(p, "SNBaka.ST.P.NoUndress", 0) == 1
                _Redress("Undress switched off")
            EndIf
        ElseIf asPick == "self"
            _TryOffAll("subject changed")   ; T2
            _Redress("subject changed")
            StorageUtil.SetIntValue(p, "SNBaka.ST.P.Self", 1 - StorageUtil.GetIntValue(p, "SNBaka.ST.P.Self", 0))
            StorageUtil.StringListClear(p, "SNBaka.ST.P.Queue")    ; the queue belongs to one subject
            _PanelReset()
        ElseIf StringUtil.Find(asPick, "pack:") == 0
            _BrowseOff()   ; T2
            StorageUtil.SetStringValue(p, "SNBaka.ST.P.Pack", StringUtil.Substring(asPick, 5))
            StorageUtil.UnsetStringValue(p, "SNBaka.ST.P.Design")
        ElseIf StringUtil.Find(asPick, "design:") == 0
            StorageUtil.SetStringValue(p, "SNBaka.ST.P.Design", StringUtil.Substring(asPick, 7))
            If _PreviewOn() && _MayApply(subj)   ; T2: put the design on to look at it
                _BrowseOff()
                String bSec = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Pack", "")
                String bNm = StringUtil.Substring(asPick, 7)
                If _TryOn(subj, bSec, bNm, -1)
                    StorageUtil.SetStringValue(p, "SNBaka.ST.P.Browse", bSec + "|" + bNm)
                EndIf
            EndIf
        ElseIf StringUtil.Find(asPick, "color:") == 0
            String sec = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Pack", "")
            String nm = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Design", "")
            If sec != "" && nm != "" && _MayApply(subj)
                StorageUtil.StringListAdd(p, "SNBaka.ST.P.Queue", sec + "|" + nm + "|" + StringUtil.Substring(asPick, 6), True)
                Debug.Trace("[SNBaka.ST][PANEL] queued '" + nm + "' (" + sec + ") for " + subj.GetDisplayName() + " - " + StorageUtil.StringListCount(p, "SNBaka.ST.P.Queue") + " queued")
                If _PreviewOn()   ; T2: the looked-at mark becomes the queued one, in its colour
                    _BrowseOff()
                    Int qc = -1
                    If StringUtil.Substring(asPick, 6) != "default"
                        qc = _HexToInt(StringUtil.Substring(asPick, 6))
                    EndIf
                    _TryOn(subj, sec, nm, qc)
                EndIf
            EndIf
            _PanelReset()
        ElseIf StringUtil.Find(asPick, "unq:") == 0
            String ue = StorageUtil.StringListGet(p, "SNBaka.ST.P.Queue", StringUtil.Substring(asPick, 4) as Int)
            StorageUtil.StringListRemoveAt(p, "SNBaka.ST.P.Queue", StringUtil.Substring(asPick, 4) as Int)
            Int ua = StringUtil.Find(ue, "|")
            If ua > 0   ; T2: a mark taken out of the queue comes off the body
                String urest = StringUtil.Substring(ue, ua + 1)
                Int ub = StringUtil.Find(urest, "|")
                _TryOff(StringUtil.Substring(ue, 0, ua), StringUtil.Substring(urest, 0, ub))
            EndIf
        ElseIf asPick == "apply"
            Bool describeNext = _QueueNeedsDescription()
            _TryOffAll("Apply - the real marks go on next")   ; T2
            _PanelApplyQueue(subj)
            If !describeNext
                _Redress("applied")   ; T2
                Return    ; not a stay action: the panel has closed
            EndIf
            ; S327: Apply kept the menu open (Ask for Descriptions) - show what needs describing
            If StorageUtil.StringListCount(None, "SNBaka.ST.DescQueue") > 0
                StorageUtil.SetStringValue(p, "SNBaka.ST.P.Tab", "describe")
            EndIf
        ElseIf StringUtil.Find(asPick, "rm:") == 0
            Int idx = StringUtil.Substring(asPick, 3) as Int
            String[] parts = _EntryParts(StorageUtil.StringListGet(subj, "SNBaka.ST.Applied", idx))
            If parts.Length >= 2 && parts[0] != "" && parts[1] != ""
                RemoveTattoo(subj, parts[0], parts[1], True, "panel")
            EndIf
            StorageUtil.UnsetIntValue(p, "SNBaka.ST.P.Worn")
        ElseIf asPick == "rmall"
            RemoveAllFromActor(subj, "panel")
        EndIf
    EndIf
    If _PreviewOn() && _PreviewTab(StorageUtil.GetStringValue(p, "SNBaka.ST.P.Tab", "tattoo")) && _MayApply(_PanelSubject(akTarget))
        _Undress(_PanelSubject(akTarget))   ; T2: the preview shows skin (Undress switch)
    EndIf
    DeDService.PanelPush("slavetats", _PanelMainJson(akTarget))
EndFunction

Function _PanelApplyQueue(Actor akSubject) Global
    Actor p = Game.GetPlayer()
    Int n = StorageUtil.StringListCount(p, "SNBaka.ST.P.Queue")
    If !_MayApply(akSubject)
        Debug.Trace("[SNBaka.ST][PANEL] apply REFUSED - " + akSubject.GetDisplayName() + " has not agreed")
        n = 0
    EndIf
    String mode = "picker"
    If akSubject == p
        mode = "self"
    ElseIf _BoundUnwilling(akSubject)
        mode = "bound"   ; S448d: sdb_tattoo_forced_bound, not sdb_tattoo_applied
        Debug.Trace("[SNBaka.ST][PANEL] S448d apply on " + akSubject.GetDisplayName() + " by force (arms bound)")
    EndIf
    Int ok = 0
    Int i = 0
    While i < n
        String e = StorageUtil.StringListGet(p, "SNBaka.ST.P.Queue", i)
        Int a = StringUtil.Find(e, "|")
        String rest = StringUtil.Substring(e, a + 1)
        Int b = StringUtil.Find(rest, "|")
        String sec = StringUtil.Substring(e, 0, a)
        String nm = StringUtil.Substring(rest, 0, b)
        String hex = StringUtil.Substring(rest, b + 1)
        Int color = -1
        If hex != "default"
            color = _HexToInt(hex)
        EndIf
        If ApplyTattoo(akSubject, sec, nm, color, True, mode)
            ok += 1
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka.ST][PANEL] Apply: " + ok + " of " + n + " queued mark(s) applied to " + akSubject.GetDisplayName() + " method=" + _PanelMethod(akSubject))
    If ok < n
        ; S322 (dogfood: two self-marks refused silently): tell the player. SlaveTats' own refusal has no reason
        ; code; on a character with many RaceMenu body overlays the usual cause is no free overlay slot.
        Debug.Notification("SlaveTats could not apply " + (n - ok) + " of " + n + " mark(s).")
        Debug.Trace("[SNBaka.ST][PANEL] Apply: SlaveTats refused " + (n - ok) + " mark(s) on " + akSubject.GetDisplayName() + " - no reason given by SlaveTats; check free overlay slots (skee64.ini iNumOverlays) and test the same design from SlaveTats' own MCM")
    EndIf
    StorageUtil.StringListClear(p, "SNBaka.ST.P.Queue")
    _PanelReset()
    If akSubject != p && ok > 0
        StorageUtil.UnsetFormValue(p, "SNBaka.ST.Agreed")    ; the agreement covered this sitting
    EndIf
EndFunction

String Function _PanelMainJson(Actor akTarget) Global
    Actor p = Game.GetPlayer()
    Actor subj = _PanelSubject(akTarget)
    String method = _PanelMethod(subj)
    Bool mayApply = _MayApply(subj)
    String tab = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Tab", "tattoo")
    Int toDescribe = StorageUtil.StringListCount(None, "SNBaka.ST.DescQueue")
    If tab != "makeup" && tab != "worn" && !(tab == "describe" && toDescribe > 0)
        tab = "tattoo"
    EndIf
    Int worn = StorageUtil.StringListCount(subj, "SNBaka.ST.Applied")
    ; S382: the marks other mods applied (SlaveTats' own records), listed after the module's own
    String foreignJoined = _WornForeignJoined(subj)
    String[] foreign
    Int nForeign = 0
    If foreignJoined != ""
        foreign = StringUtil.Split(foreignJoined, "~")
        nForeign = foreign.Length
    EndIf
    String wornF = StorageUtil.GetStringValue(p, "SNBaka.ST.P.WornF", "")
    Int queued = StorageUtil.StringListCount(p, "SNBaka.ST.P.Queue")
    String subjName = subj.GetDisplayName()
    If subj == p
        subjName = "Yourself"
    EndIf
    String status = "willing"
    If method == "forced" && _BoundUnwilling(subj)
        status = "forced: arms bound"   ; S448d draft (register 138)
    ElseIf method == "forced"
        status = "forced: downed"
    ElseIf subj != p && mayApply
        status = "willing: agreed"
    ElseIf subj != p
        status = "has not agreed"
    EndIf
    If queued > 0
        status += " - " + queued + " queued"
    EndIf
    String eyebrow = "Tattoo"
    If tab == "makeup"
        eyebrow = "Makeup"
    ElseIf tab == "worn"
        eyebrow = "Worn"
    ElseIf tab == "describe"
        eyebrow = "Describe"
    EndIf
    String items = ""
    String steps = ""
    String notice = ""
    Int wornSel = StorageUtil.GetIntValue(p, "SNBaka.ST.P.Worn", -1)
    If tab == "describe"
        ; S327 (D-T8): every design waiting for a description - its edit row (Save) and a Skip tile
        status = toDescribe + " new mark(s) to describe"
        Int q = 0
        While q < toDescribe
            String e = StorageUtil.StringListGet(None, "SNBaka.ST.DescQueue", q)
            Int bar = StringUtil.Find(e, "|")
            String dSec = StringUtil.Substring(e, 0, bar)
            String dNm = StringUtil.Substring(e, bar + 1)
            If items != ""
                items += ","
            EndIf
            items += "{\"id\":" + _Q("desc|" + dSec + "|" + dNm) + ",\"input\":true,\"label\":" + _Q(dNm + " (" + dSec + ")") + ",\"value\":\"\",\"placeholder\":" + _Q(DescriptionOf(dSec, dNm)) + ",\"button\":\"Save\",\"stay\":true}"
            items += ",{\"id\":\"dskip:" + q + "\",\"label\":" + _Q("Skip: " + dNm) + ",\"stay\":true}"
            q += 1
        EndWhile
    ElseIf tab == "worn" && wornF != ""
        ; S382: another mod's mark - its description (editable); never removed here (the other mod owns it)
        String[] fp = _EntryParts(wornF)
        steps = "[\"Worn\"," + _Q(fp[1]) + "]"
        status = DescriptionOfWorn(fp[0], fp[1]) + " - applied by another mod; DeD describes it but does not remove it."
        items = _DescEditItem(fp[0], fp[1])
    ElseIf tab == "worn" && wornSel >= 0 && wornSel < worn
        ; S326: one worn mark - its description (editable) and Remove
        String[] wp = _EntryParts(StorageUtil.StringListGet(subj, "SNBaka.ST.Applied", wornSel))
        steps = "[\"Worn\"," + _Q(wp[1]) + "]"
        status = DescriptionOf(wp[0], wp[1])
        items = _DescEditItem(wp[0], wp[1])
        items += ",{\"id\":\"rm:" + wornSel + "\",\"label\":\"Remove this mark\",\"state\":\"danger\",\"stay\":true}"
    ElseIf tab == "worn"
        steps = "[\"Worn\"]"
        Int i = 0
        While i < worn
            String[] parts = _EntryParts(StorageUtil.StringListGet(subj, "SNBaka.ST.Applied", i))
            If parts.Length >= 2 && parts[1] != ""
                If items != ""
                    items += ","
                EndIf
                items += "{\"id\":\"worn:" + i + "\",\"label\":" + _Q(parts[1] + " (" + parts[0] + ")") + ",\"stay\":true}"
            EndIf
            i += 1
        EndWhile
        Int fi = 0   ; S382
        While fi < nForeign
            String[] fq = _EntryParts(foreign[fi])
            If fq[1] != ""
                If items != ""
                    items += ","
                EndIf
                items += "{\"id\":\"wornf:" + fi + "\",\"label\":" + _Q(fq[1] + " (" + fq[0] + ") - another mod's") + ",\"stay\":true}"
            EndIf
            fi += 1
        EndWhile
        If items == ""
            notice = "{\"title\":\"Nothing worn\",\"text\":\"No marks on this character.\"}"
        EndIf
    ElseIf !mayApply
        notice = "{\"title\":\"They have not agreed\",\"text\":\"Ask them in conversation first.\"}"
        ; S448: Ask to tattoo - the NPC decides (draft, register 137)
        items = "{\"id\":\"ask\",\"label\":\"Ask to tattoo\",\"reason\":" + _Q("Ask " + subj.GetDisplayName() + " whether you may tattoo them. They decide.") + "}"
    Else
        String sec = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Pack", "")
        String nm = StorageUtil.GetStringValue(p, "SNBaka.ST.P.Design", "")
        If sec == ""
            steps = "[\"Pack\"]"
            ; the queue first (tap to take one back out)
            Int q = 0
            While q < queued
                String e = StorageUtil.StringListGet(p, "SNBaka.ST.P.Queue", q)
                Int a = StringUtil.Find(e, "|")
                String rest = StringUtil.Substring(e, a + 1)
                Int b = StringUtil.Find(rest, "|")
                If items != ""
                    items += ","
                EndIf
                items += "{\"id\":\"unq:" + q + "\",\"label\":" + _Q("Queued: " + StringUtil.Substring(rest, 0, b) + " (" + StringUtil.Substring(e, 0, a) + ")") + ",\"state\":\"on\",\"stay\":true}"
                q += 1
            EndWhile
            ; S321: the pack tiles are built natively (fast, and immune to Papyrus' case pooling).
            String packItems = DeDService.STPackItemsJson(tab, StorageUtil.StringListToArray(p, "SNBaka.ST.Off." + method),                 StorageUtil.StringListToArray(p, "SNBaka.ST.StyleMakeup"), StorageUtil.StringListToArray(p, "SNBaka.ST.StyleTattoo"))
            If packItems != ""
                If items != ""
                    items += ","
                EndIf
                items += packItems
            EndIf
            If packItems == ""
                notice = "{\"title\":\"No packs\",\"text\":\"No pack is switched on for this. See Settings.\"}"
            EndIf
        ElseIf nm == ""
            steps = "[\"Pack\"," + _Q(sec) + "]"
            String[] names = GetSetNames(sec)
            Int i = 0
            While i < names.Length
                If names[i] != "" && _WearableBy(subj, sec, names[i])
                    If items != ""
                        items += ","
                    EndIf
                    items += "{\"id\":" + _Q("design:" + names[i]) + ",\"label\":" + _Q(names[i]) + ",\"stay\":true}"
                EndIf
                i += 1
            EndWhile
            If items == ""
                notice = "{\"title\":\"Nothing wearable\",\"text\":\"No design in this pack fits this body.\"}"
            EndIf
        Else
            steps = "[\"Pack\"," + _Q(sec) + "," + _Q(nm) + "]"
            status = DescriptionOf(sec, nm)   ; S326
            items = _DescEditItem(sec, nm) + ","
            items += "{\"id\":\"color:default\",\"label\":\"Pack colour\",\"stay\":true},{\"id\":\"color:1a1a1a\",\"label\":\"Black\",\"stay\":true},{\"id\":\"color:8b1a1a\",\"label\":\"Red\",\"stay\":true},{\"id\":\"color:b01030\",\"label\":\"Crimson\",\"stay\":true},{\"id\":\"color:550a0a\",\"label\":\"Dark Red\",\"stay\":true},{\"id\":\"color:1a1a8b\",\"label\":\"Blue\",\"stay\":true},{\"id\":\"color:1a6b1a\",\"label\":\"Green\",\"stay\":true},{\"id\":\"color:5a1a8b\",\"label\":\"Purple\",\"stay\":true},{\"id\":\"color:c05a8b\",\"label\":\"Pink\",\"stay\":true}"
        EndIf
    EndIf
    String footer = ""
    If akTarget && akTarget != p
        footer = "{\"id\":\"self\",\"kind\":\"toggle\",\"label\":\"Tattoo Self\",\"on\":" + _B(subj == p) + ",\"stay\":true}"
    EndIf
    If tab != "worn" && tab != "describe" && queued > 0 && mayApply
        If footer != ""
            footer += ","
        EndIf
        ; S327: with Ask for Descriptions on and a first-time design in the queue, Apply keeps the menu open on Describe
        String applyStay = ""
        If _QueueNeedsDescription()
            applyStay = ",\"stay\":true"
        EndIf
        footer += "{\"id\":\"apply\",\"kind\":\"button\",\"label\":\"Apply (" + queued + ")\"" + applyStay + "}"
    EndIf
    Bool preview = _PreviewOn() && _PreviewTab(tab) && mayApply   ; T2 (S330)
    If preview
        If footer != ""
            footer += ","
        EndIf
        footer += "{\"id\":\"undress\",\"kind\":\"toggle\",\"label\":\"Undress\",\"on\":" + _B(StorageUtil.GetIntValue(p, "SNBaka.ST.P.NoUndress", 0) == 0) + ",\"stay\":true}"
    EndIf
    If tab == "describe"
        If footer != ""
            footer += ","
        EndIf
        footer += "{\"id\":\"dskipall\",\"kind\":\"button\",\"label\":\"Skip All\",\"stay\":true},{\"id\":\"ddone\",\"kind\":\"button\",\"label\":\"Done\"}"
    EndIf
    If tab == "worn" && worn > 0
        If footer != ""
            footer += ","
        EndIf
        footer += "{\"id\":\"rmall\",\"kind\":\"button\",\"label\":\"Remove All\",\"stay\":true}"
    EndIf
    ; S321: the tab id goes out as a whole literal (a pooled variable could come back as "Tattoo").
    String out = "{\"module\":\"slavetats\",\"section\":\"main\",\"tab\":\"tattoo\",\"layout\":\"list\""
    If tab == "makeup"
        out = "{\"module\":\"slavetats\",\"section\":\"main\",\"tab\":\"makeup\",\"layout\":\"list\""
    ElseIf tab == "worn"
        out = "{\"module\":\"slavetats\",\"section\":\"main\",\"tab\":\"worn\",\"layout\":\"list\""
    ElseIf tab == "describe"
        out = "{\"module\":\"slavetats\",\"section\":\"main\",\"tab\":\"describe\",\"layout\":\"list\""
    EndIf
    out += ",\"tabs\":[{\"id\":\"tattoo\",\"label\":\"Tattoo\"},{\"id\":\"makeup\",\"label\":\"Makeup\"},{\"id\":\"worn\",\"label\":\"Worn\",\"count\":" + (worn + nForeign) + "}"
    If toDescribe > 0
        out += ",{\"id\":\"describe\",\"label\":\"Describe\",\"count\":" + toDescribe + "}"
    EndIf
    out += "]"
    out += ",\"header\":{\"eyebrow\":\"" + eyebrow + "\",\"name\":" + _Q(subjName) + ",\"status\":" + _Q(status) + "}"
    out += ",\"items\":[" + items + "]"
    If steps != ""
        out += ",\"steps\":" + steps
    EndIf
    If footer != ""
        out += ",\"footer\":[" + footer + "]"
    EndIf
    If notice != ""
        out += ",\"notice\":" + notice
    EndIf
    If preview
        out += ",\"preview\":{\"actor\":\"" + subj.GetFormID() + "\"}"
    EndIf
    Return out + "}"
EndFunction

; Listed on a panel tab: a tattoo pack (never Baka's spank pack), ON for the method, filed under the tab's style.
Bool Function _PackListed(String asSection, String asMethod, String asStyle) Global
    Return asSection != "" && !_IsBakaPack(asSection) && PackOn(asSection, asMethod) && StyleOf(asSection) == asStyle
EndFunction

String Function _PanelSettingsJson() Global
    Actor p = Game.GetPlayer()
    ; S321: built natively (see SNBakaUI.STSettingsJson); the Papyrus body below is unreachable reference text.
    Return DeDService.STSettingsJson(StorageUtil.StringListToArray(p, "SNBaka.ST.Off.forced"), StorageUtil.StringListToArray(p, "SNBaka.ST.Off.voluntary"),         StorageUtil.StringListToArray(p, "SNBaka.ST.StyleMakeup"), StorageUtil.StringListToArray(p, "SNBaka.ST.StyleTattoo"),         StorageUtil.GetIntValue(p, "SNBaka.ST.Observe", 1) == 1, StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientPct", 35), StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientNarr", 0) == 1, \
        StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) == 1, _ColorPalette().Find(StorageUtil.GetIntValue(p, "SNBaka.ST.DefaultColor", 0)), \
        StorageUtil.GetIntValue(p, "SNBaka.ST.RemoveOnRelease", 1) == 1, StorageUtil.GetFloatValue(p, "SNBaka.ST.AmbientFloor", 600.0), \
        StorageUtil.GetIntValue(p, "SNBaka.ST.AskDesc", 0) == 1, StorageUtil.GetIntValue(p, "SNBaka.ST.AutoDesc", 1) == 1)
    String[] sections = GetSections()
    String forced = ""
    String vol = ""
    String style = ""
    Int shown = 0
    Int i = 0
    While i < sections.Length
        String s = sections[i]
        If s != "" && !_IsBakaPack(s)
            If forced != ""
                forced += ","
                vol += ","
                style += ","
            EndIf
            forced += "{\"key\":" + _Q("on.forced." + s) + ",\"type\":\"toggle\",\"label\":" + _Q(s) + ",\"value\":" + _B(PackOn(s, "forced")) + "}"
            vol += "{\"key\":" + _Q("on.voluntary." + s) + ",\"type\":\"toggle\",\"label\":" + _Q(s) + ",\"value\":" + _B(PackOn(s, "voluntary")) + "}"
            style += "{\"key\":" + _Q("style." + s) + ",\"type\":\"choice\",\"label\":" + _Q(s) + ",\"value\":\"" + StyleOf(s) + "\",\"options\":[{\"value\":\"tattoo\",\"label\":\"Tattoo\"},{\"value\":\"makeup\",\"label\":\"Makeup\"}]}"
            shown += 1
        EndIf
        i += 1
    EndWhile
    String out = "{\"module\":\"slavetats\",\"section\":\"settings\",\"settings\":["
    out += "{\"group\":\"Packs\",\"settings\":[{\"key\":\"scan.info\",\"type\":\"text\",\"label\":\"Packs found\",\"desc\":\"Rescanned on every game load and when this menu opens.\",\"value\":\"" + shown + "\"}]}"
    out += ",{\"group\":\"Forced (downed) packs\",\"settings\":[" + forced + "]}"
    out += ",{\"group\":\"Voluntary packs\",\"settings\":[" + vol + "]}"
    out += ",{\"group\":\"Tattoo or makeup\",\"settings\":[" + style + "]}"
    out += ",{\"group\":\"Exposure\",\"settings\":["
    out += "{\"key\":\"ambient.on\",\"type\":\"toggle\",\"label\":\"Ambient Observation Cues\",\"value\":" + _B(StorageUtil.GetIntValue(p, "SNBaka.ST.Observe", 1) == 1) + "}"
    out += ",{\"key\":\"ambient.pct\",\"type\":\"slider\",\"label\":\"Ambient Exposure Chance\",\"value\":" + StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientPct", 35) + ",\"min\":0,\"max\":100,\"step\":5,\"unit\":\"%\"}"
    out += ",{\"key\":\"ambient.narr\",\"type\":\"toggle\",\"label\":\"Tattoo Ambient Narration\",\"value\":" + _B(StorageUtil.GetIntValue(p, "SNBaka.ST.AmbientNarr", 0) == 1) + "}"
    out += "]}]}"
    Return out
EndFunction

; asValue is the raw JSON value from the page: true / false / "text" / 35.
Function _PanelSetting(String asKey, String asValue) Global
    Actor p = Game.GetPlayer()
    String v = asValue
    If StringUtil.GetNthChar(v, 0) == "\""
        v = StringUtil.Substring(v, 1, StringUtil.GetLength(v) - 2)
    EndIf
    Bool ok = True
    If StringUtil.Find(asKey, "on.forced.") == 0
        SetPackOn(StringUtil.Substring(asKey, 10), "forced", v == "true")
    ElseIf StringUtil.Find(asKey, "on.voluntary.") == 0
        SetPackOn(StringUtil.Substring(asKey, 13), "voluntary", v == "true")
    ElseIf StringUtil.Find(asKey, "style.") == 0
        SetStyle(StringUtil.Substring(asKey, 6), v)
    ElseIf asKey == "ambient.on"
        StorageUtil.SetIntValue(p, "SNBaka.ST.Observe", (v == "true") as Int)
    ElseIf asKey == "ambient.pct"
        StorageUtil.SetIntValue(p, "SNBaka.ST.AmbientPct", v as Int)
    ElseIf asKey == "ambient.narr"
        StorageUtil.SetIntValue(p, "SNBaka.ST.AmbientNarr", (v == "true") as Int)
    ; Phase 3 leg 2 (S324): the MCM page's remaining rows, same keys
    ElseIf asKey == "ambient.floor"
        StorageUtil.SetFloatValue(p, "SNBaka.ST.AmbientFloor", v as Float)
    ElseIf asKey == "mod.enabled"
        StorageUtil.SetIntValue(p, "SNBaka.ST.Enabled", (v == "true") as Int)
    ElseIf asKey == "mod.release"
        StorageUtil.SetIntValue(p, "SNBaka.ST.RemoveOnRelease", (v == "true") as Int)
    ElseIf asKey == "mod.askdesc"
        StorageUtil.SetIntValue(p, "SNBaka.ST.AskDesc", (v == "true") as Int)
    ElseIf asKey == "mod.autodesc"
        StorageUtil.SetIntValue(p, "SNBaka.ST.AutoDesc", (v == "true") as Int)
        Debug.Trace("[SNBaka.ST] Automatic Descriptions set to " + v + " -- S329")
    ElseIf asKey == "mod.color"
        Int[] pal = _ColorPalette()
        Int ci = v as Int
        If ci >= 0 && ci < pal.Length
            StorageUtil.SetIntValue(p, "SNBaka.ST.DefaultColor", pal[ci])
        Else
            ok = False
        EndIf
    Else
        ok = False
    EndIf
    String val = asValue
    If val == ""
        val = "null"
    EndIf
    Debug.Trace("[SNBaka.ST][PANEL] setting " + asKey + " = " + asValue + " ok=" + ok)
    DeDService.PanelSettingResult("slavetats", "{\"key\":" + _Q(asKey) + ",\"value\":" + val + ",\"ok\":" + _B(ok) + "}")
EndFunction

; ------------------------------------------------------------------
; S316 MAKEUP LANES (placeholder text; register entry 60)
; ------------------------------------------------------------------
; Down-tab "Force Makeup": a random Forced-method makeup pack entry the victim can wear.
Bool Function ForcedMakeup(Actor akAggressor, Actor akVictim, Bool abVisible = False) Global
    If !akAggressor || !akVictim || !Installed()
        Debug.Trace("[SNBaka.ST] ForcedMakeup: REFUSED [null/absent]")
        Return False
    EndIf
    String[] pick
    If abVisible
        pick = CuratedVisiblePick(akVictim, "forced", "makeup")   ; S377 AC4d
    Else
        pick = CuratedLLMPick(akVictim, "forced", "makeup")
    EndIf
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        Debug.Trace("[SNBaka.ST] ForcedMakeup: REFUSED [noeligible] - no enabled Forced makeup pack fits " + akVictim.GetDisplayName())
        Return False
    EndIf
    Debug.Trace("[SNBaka.ST] ForcedMakeup: '" + pick[1] + "' (" + pick[0] + ") on " + akVictim.GetDisplayName())
    Bool ok = ApplyTattoo(akVictim, pick[0], pick[1], -1, True, "forced")
    _NoteForced(akVictim, pick, ok)
    Return ok
EndFunction

; ApplyMakeup action (willing): a random Voluntary-method makeup pack entry the target can wear.
Bool Function WillingMakeup(Actor akTarget) Global
    If !akTarget || !Installed()
        Return False
    EndIf
    String[] pick = CuratedLLMPick(akTarget, "voluntary", "makeup")
    If pick.Length < 2 || pick[0] == "" || pick[1] == ""
        Debug.Trace("[SNBaka.ST] WillingMakeup: REFUSED [noeligible] - no enabled Voluntary makeup pack fits " + akTarget.GetDisplayName())
        Return False
    EndIf
    Debug.Trace("[SNBaka.ST] WillingMakeup: '" + pick[1] + "' (" + pick[0] + ") on " + akTarget.GetDisplayName())
    Return ApplyTattoo(akTarget, pick[0], pick[1], -1, True, "makeup")
EndFunction

; The MCM's default-colour palette (DeD_MCM._ST_ColorPalette, same order; 0 = pack default). Phase 3 leg 2 (S324).
Int[] Function _ColorPalette() Global
    Int[] pal = new Int[9]
    pal[0] = 0x000000
    pal[1] = 0x1a1a1a
    pal[2] = 0x8b1a1a
    pal[3] = 0xb01030
    pal[4] = 0x550a0a
    pal[5] = 0x1a1a8b
    pal[6] = 0x1a6b1a
    pal[7] = 0x5a1a8b
    pal[8] = 0xc05a8b
    Return pal
EndFunction

; ------------------------------------------------------------------
; S326 (tattoo-overhaul 9, step A): DESCRIPTIONS
; ------------------------------------------------------------------
; The text SkyrimNet sees for a design: the custom description, else the automatic one (the shared file
; Data/SKSE/Plugins/DeD/TattooDescriptions.json, read natively), else 'name' (pack) as before.
String Function DescriptionOf(String asSection, String asName) Global
    String d = DeDService.STDescription(asSection, asName)
    If d != ""
        Return d
    EndIf
    Return "'" + asName + "' (" + asSection + ")"
EndFunction

; The panel's edit row for one design. The id carries section and name, so the Baka DLL saves the text itself (never
; through Papyrus, which pools strings case-insensitively) and then forwards the act here to re-push.
String Function _DescEditItem(String asSection, String asName) Global
    Return "{\"id\":" + _Q("desc|" + asSection + "|" + asName) + ",\"input\":true,\"label\":\"Description\",\"value\":" + _Q(DeDService.STCustomDescription(asSection, asName)) + ",\"placeholder\":" + _Q(DescriptionOf(asSection, asName)) + ",\"button\":\"Save\",\"stay\":true}"
EndFunction

; ------------------------------------------------------------------
; S329 (tattoo-overhaul 9, step D, D-T10): AUTOMATIC DESCRIPTIONS
; ------------------------------------------------------------------
; With "Automatic Descriptions" on (SNBaka.ST.AutoDesc, default on), a design that is applied, or worn and seen, and has
; no description yet is queued natively; one at a time its texture facts (SNBakaUI, TattooVision.cpp) go to SkyrimNet
; through ded_tattoo_describe, and the answer is saved as the design's automatic description in the shared file. The
; callback is hosted on the module's own host quest (DeD_SlaveTatsHost.OnTattooDescribed, S457 L5).
Function _AutoDescribe(String asSection, String asName) Global
    If StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.AutoDesc", 1) != 1
        Return
    EndIf
    If DeDService.STAutoDescribeQueue(asSection, asName)
        Debug.Trace("[SNBaka.ST] auto description queued: '" + asName + "' (" + asSection + ") -- S329")
    EndIf
    _AutoDescribeKick()
EndFunction

Function _AutoDescribeKick() Global
    If StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.AutoDesc", 1) != 1
        Return
    EndIf
    String ctx = DeDService.STAutoDescribeNext()
    If ctx == ""
        Return
    EndIf
    Quest host = DeDService.ModuleHost("slavetats") as Quest   ; S457 L5: the module's own host answers
    Int sent = 0
    If host
        sent = SkyrimNetApi.SendCustomPromptToLLM("ded_tattoo_describe", "", ctx, host, "DeD_SlaveTatsHost", "OnTattooDescribed")
    EndIf
    Debug.Trace("[SNBaka.ST] auto description ASK sent=" + sent + " ctx=" + ctx + " -- S329")
    If sent != 1
        DeDService.STAutoDescribeDone("", 0)
    EndIf
EndFunction

Function OnAutoDescribed(String asResponse, Int aiSuccess) Global
    Bool saved = DeDService.STAutoDescribeDone(asResponse, aiSuccess)
    Debug.Trace("[SNBaka.ST] auto description ANSWER success=" + aiSuccess + " saved=" + saved + ": " + asResponse + " -- S329")
    _AutoDescribeKick()
EndFunction

; S382 (a user: "describing slavetats tattoos that are applied by other mods"): the marks SlaveTats' own records hold on
; an actor that this module did not apply, as "section|name|area" joined by "~" ("" = none). Worn or covered alike (the
; Worn tab lists what is on the body); spank makeup stays out, as everywhere.
String Function _WornForeignJoined(Actor akSubject) Global
    String out = ""
    If !akSubject || !Installed()
        Return out
    EndIf
    String own = "~"
    Int n0 = StorageUtil.StringListCount(akSubject, "SNBaka.ST.Applied")
    Int k = 0
    While k < n0
        String[] op = _EntryParts(StorageUtil.StringListGet(akSubject, "SNBaka.ST.Applied", k))
        own += op[0] + "|" + op[1] + "~"
        k += 1
    EndWhile
    Int matches = JValue.addToPool(JArray.object(), "SNBaka-ST-WornQuery")
    Bool qErr = SlaveTats.query_applied_tattoos(akSubject, 0, matches)
    If qErr
        Debug.Trace("[SNBaka.ST] _WornForeignJoined: query_applied_tattoos error on " + akSubject.GetDisplayName() + " - none listed (S382)")
    Else
        Int n = JArray.count(matches)
        Int i = 0
        While i < n
            Int e = JArray.getObj(matches, i)
            String sec = JMap.getStr(e, "section")
            String nm = JMap.getStr(e, "name")
            String markKey = sec + "|" + nm
            If sec != "" && nm != "" && !_SectionIsSpankMakeup(sec) && StringUtil.Find(own, "~" + markKey + "~") < 0 && StringUtil.Find("~" + out, "~" + markKey + "|") < 0
                If out != ""
                    out += "~"
                EndIf
                out += markKey + "|" + JMap.getStr(e, "area")
            EndIf
            i += 1
        EndWhile
    EndIf
    JValue.cleanPool("SNBaka-ST-WornQuery")
    Return out
EndFunction

; S386: SlaveTats activated a mark on someone (its SlaveTats-added event, forwarded by DeD_SlaveTatsHost). A mark this module
; applied itself, or one the tattoo menu is only trying on, is not "another mod's". Anything else is queued for a
; description like a mark applied outside the menu (with "Ask for Descriptions" on) and for an automatic description.
Function OnForeignApplied(String asSection, String asName, Actor akTarget) Global
    If !akTarget || asSection == "" || asName == "" || !Installed()
        Return
    EndIf
    Actor p = Game.GetPlayer()
    If StorageUtil.GetIntValue(p, "SNBaka.ST.Enabled", 1) != 1 || _SectionIsSpankMakeup(asSection)
        Return
    EndIf
    String markKey = asSection + "|" + asName
    Utility.Wait(1.5)   ; the module's own apply writes its record right after SlaveTats returns
    If StorageUtil.StringListFind(p, "SNBaka.ST.P.Tried", markKey) >= 0 || StorageUtil.GetStringValue(p, "SNBaka.ST.P.Browse", "") == markKey
        Return   ; the menu's preview
    EndIf
    Int n = StorageUtil.StringListCount(akTarget, "SNBaka.ST.Applied")
    Int i = 0
    While i < n
        String[] op = _EntryParts(StorageUtil.StringListGet(akTarget, "SNBaka.ST.Applied", i))
        If op[0] == asSection && op[1] == asName
            Return   ; the module's own
        EndIf
        i += 1
    EndWhile
    Debug.Trace("[SNBaka.ST] another mod applied '" + asName + "' (" + asSection + ") on " + akTarget.GetDisplayName() + " - queued for a description -- S386")
    _QueueDescription(asSection, asName, "foreign")
    _AutoDescribe(asSection, asName)
EndFunction

; DescriptionOf for a mark someone is wearing: also queues the automatic description when the design has none yet.
String Function DescriptionOfWorn(String asSection, String asName) Global
    _AutoDescribe(asSection, asName)
    Return DescriptionOf(asSection, asName)
EndFunction

; ------------------------------------------------------------------
; S327 (tattoo-overhaul 9, step B, D-T8): DESCRIPTION REQUESTS
; ------------------------------------------------------------------
; With "Ask for Descriptions" on (SNBaka.ST.AskDesc, default off), every successful apply of a design that has no custom
; description and was not skipped adds "section|name" to SNBaka.ST.DescQueue (None key, no duplicates). Marks applied
; outside this menu also get a corner notification; the queue shows as the tattoo section's Describe tab. The player's
; own Apply (this menu) stays open on that tab. Saving a description or skipping removes the entry.
Function _QueueDescription(String asSection, String asName, String asMode) Global
    If StorageUtil.GetIntValue(Game.GetPlayer(), "SNBaka.ST.AskDesc", 0) != 1
        Return
    EndIf
    If !DeDService.STNeedsDescription(asSection, asName)
        Return
    EndIf
    If StorageUtil.StringListFind(None, "SNBaka.ST.DescQueue", asSection + "|" + asName) >= 0
        Return
    EndIf
    StorageUtil.StringListAdd(None, "SNBaka.ST.DescQueue", asSection + "|" + asName, False)
    Debug.Trace("[SNBaka.ST] description request queued: '" + asName + "' (" + asSection + ") mode=" + asMode)
    If asMode != "picker" && asMode != "self" && asMode != "bound"   ; S448d: bound = a panel apply too
        Debug.Notification("New mark: " + asName + ". Describe it in the DeD menu (SlaveTats, Describe).")
    EndIf
EndFunction

; Does the panel's apply queue hold a design that will need a description (so Apply should keep the menu open)?
Bool Function _QueueNeedsDescription() Global
    Actor p = Game.GetPlayer()
    If StorageUtil.GetIntValue(p, "SNBaka.ST.AskDesc", 0) != 1
        Return False
    EndIf
    Int n = StorageUtil.StringListCount(p, "SNBaka.ST.P.Queue")
    Int i = 0
    While i < n
        String e = StorageUtil.StringListGet(p, "SNBaka.ST.P.Queue", i)
        Int a = StringUtil.Find(e, "|")
        String rest = StringUtil.Substring(e, a + 1)
        Int b = StringUtil.Find(rest, "|")
        If DeDService.STNeedsDescription(StringUtil.Substring(e, 0, a), StringUtil.Substring(rest, 0, b))
            Return True
        EndIf
        i += 1
    EndWhile
    Return False
EndFunction

; Remove one "section|name" from the request queue (case-insensitive: Papyrus pools strings that way).
Function _DescQueueDropKey(String asKey) Global
    Int i = StorageUtil.StringListCount(None, "SNBaka.ST.DescQueue")
    While i > 0
        i -= 1
        If StorageUtil.StringListGet(None, "SNBaka.ST.DescQueue", i) == asKey
            StorageUtil.StringListRemoveAt(None, "SNBaka.ST.DescQueue", i)
        EndIf
    EndWhile
EndFunction
