; Papyrus stub for SkyrimNet_BakaIntegration.dll (SKSE plugin).
; If the DLL is absent all three functions are no-ops / return false,
; so the quest script falls back to vanilla Message.Show() menus.
Scriptname SNBakaUI

; Read one paired-anim offset from Data/SKSE/Plugins/SNBaka_Offsets.ini (line "asKey.asAxis = value",
; e.g. "struggle.x = -15"). asAxis is "x" (right+/left-), "y" (front+/back-), "z" (up+/down-) or "rot"
; (victim facing). Returns afDefault if the file/key is missing — so with no .ini, the built-in default
; (co-located + the action's facing) is used. Lower-cased on both sides.
Float Function GetOffset(String asKey, String asAxis, Float afDefault) Global Native

; Re-read SNBaka_Offsets.ini. Called on game load so edits to the file apply without restarting Skyrim.
Function ReloadOffsets() Global Native

; Returns true when PrismaUI is loaded and the menu view is ready.
Bool Function IsAvailable() Global Native

; Show the interact menu panel.  The result is returned asynchronously via
; the SKSE mod event "SNBaka_MenuChoice" (strArg="interact", numArg=choiceId).
;   0=BackHug  1=FrontHug  2=Kiss  3=Flirt
;   4=GrabHold 5=Struggle  6=Choke  7=WombHit
;   8=ForcedKiss 9=Spank 10=TouchChest 11=Examine
;  12=ShowOffBody [REV-84 UI label: "Ogle Body"] 13=DrunkExploit 14=DrugFood 15=Fondle
;  -1=Cancel
Function ShowInteractMenu(Actor akCaster, Actor akTarget) Global Native

; Resolves the NPC the player is targeting (crosshair, then nearest-actor fallback).
; Returns None if nobody is targeted.  Used because the interact power is self-delivered,
; so the magic effect's akTarget is always the player.
Actor Function GetInteractTarget() Global Native

; Disable/restore character-to-character collision on an actor (havok layer swap).
; Called for both participants at animation start and restored in _CleanupPair so
; actors can be positioned overlapping without the physics solver shoving them.
Function SetNoCollision(Actor akActor, Bool abDisable) Global Native

; True if the furniture is an alchemy lab or enchanting table.  Used to make a
; female bent over one of those a high-temptation spank target for SkyrimNet.
Bool Function IsCraftingTemptation(ObjectReference akFurniture) Global Native
; S460: the actors at an alchemy lab or enchanting table within 1500 units of akPlayer in their cell (akPlayer included); at most 32.
Actor[] Function CraftingTemptationActors(Actor akPlayer) Global Native

; Opens the multi-step SexLab encounter setup wizard (Roles -> Intensity ->
; Flavor -> Type).  The player's picks come back as "role;intensity;flavor;type"
; (or "cancel") and are passed to SkyrimNet_BakaIntegration._StartSexLabScene
; together with these two actors.  Only call when the player is involved.
Function ShowEncounterMenu(Actor akAggressor, Actor akVictim) Global Native

; Opens the downed-victim menu (Escalate / Investigate / Inspect / Stand Back),
; shown when the power is used on a defeated victim still on the ground. The pick
; comes back to SkyrimNet_BakaIntegration._DispatchDownedAction(choice, caster, victim):
;   0 = Escalate, 1 = Investigate, 2 = Inspect, 3 = Stand Back, <0 = cancel/stay down.
Function ShowDownedMenu(Actor akCaster, Actor akVictim) Global Native

; S472: whether the next downed menu's victim is tied (Take Them shows, Choke Down greys). Call right before ShowDownedMenu.
Function SetDownedTied(Bool abTied) Global Native

; Show the in-combat "Grapple" menu (target is hostile and actively fighting the caster). The pick
; comes back to SkyrimNet_BakaIntegration._DispatchMidCombatAction(choice, caster, target):
;   5 = Struggle (Phase 1 only), <0 = cancel.
Function ShowMidCombatMenu(Actor akCaster, Actor akTarget) Global Native

; Show the sex-spank menu panel.  json must be:
;   {"names":["Lydia","Serana"],"playerInScene":true}
; Result via "SNBaka_MenuChoice" (strArg="sexspank", numArg=choiceId).
;   0/1/2   = spank sceneNPCs[0/1/2]
;   10/11/12 = sceneNPCs[0/1/2] spank player
;   13      = player self-spank
;  -1       = cancel
Function ShowSexSpankMenu(String json) Global Native

; S418: the spank ring (hold the spank key in a scene). json: {"ids":[formId,...],"you":true}; up to 8 partners.
; False = not opened. The pick runs _SexSpank_Execute directly; nothing comes back to Papyrus.
Bool Function ShowSpankRing(String asJson) Global Native
; S418: the spank key went up - the ring commits the slice under the cursor, or cancels in the middle.
Function SpankRingRelease() Global Native
Bool Function IsSpankRingOpen() Global Native
; S474: the DeD menu during a scene (the menu key's tap, the DeD power) on a scene partner; Baka's claim skipped.
Bool Function OpenPanelInScene(Actor akTarget) Global Native

; Ground truth for who just hit akTarget, cached natively at the exact moment TESHitEvent fired.
; GetCombatTarget() is reliable enough for a follower victim (real AI targeting) but not necessarily
; for the player, so OnCreatureHitFollower uses this instead when the victim is the player.
; Returns None if nobody hit akTarget recently enough to still be cached.
Actor Function GetLastHitAggressor(Actor akTarget) Global Native

; Updates the ambient "charging toward 3s" get-up-key HUD bar (a separate, non-modal overlay -- never
; pauses the game, unlike the menus above). afPct: 0.0 (just pressed) .. 1.0 (fully charged, releasing
; now starts the QTE). Any negative value hides the bar. Safe to call every tick while the key is held.
Function SetGetUpCharge(Float afPct) Global Native

; REV-147 Feature B: pushes the ambient mode-button ON/OFF highlight state to the open
; SNBaka_Menu footer (Mephala/Molag Bal buttons). Papyrus is the arbiter -- it owns the
; SNBaka.MephalaMode / SNBaka.MolagBalMode flags and calls this at panel open and after
; every toggle; the DLL relays the payload to JS (the SetGetUpCharge invoke pattern).
Function SetModeStates(Bool abMephala, Bool abMolagBal) Global Native

; REV-72: opens the SlaveTats degradation-set picker (SNSlaveTats_Menu view). asJson is the payload
; built by SNBaka_SlaveTatsModule.BuildMenuJSON(). The player's pick comes back to
; SkyrimNet_BakaIntegration._ST_MenuChoice(slot, section, name) via the DLL's modal dispatch:
; slot is "spank"/"defeat"/"escalation"; empty section/name = cleared; "cancel" = no change.
Function ShowSlaveTatsMenu(String asJson) Global Native

; REV-92 (Task 2.3): opens the Execute accept/decline confirmation popup (SNBaka_ExecuteConfirm
; view) shown when the LLM-gate (MCM "Execution Action Use") requires the player's consent before
; a companion (level 2) or any actor (level 3) executes a downed victim. Game PAUSES while the
; popup waits (Focus pauseGame=true - a killing blow must not land mid-menu). The answer comes
; back via the SKSE mod event "SNBaka_MenuChoice" (strArg="execconfirm", numArg):
;   0 = Accept (downed-recheck then execute)   -1 = Decline / timeout / moot (refusal)
; A timeout is enforced Papyrus-side (_ExecuteGateCallback) - the popup itself never hangs.
Function ShowExecuteConfirm(Actor akInitiator, Actor akTarget) Global Native

; ---- S316 native SlaveTats helpers (dll-source/src/SlaveTatsNative.cpp) ----
; The pack index is read straight from the pack files (SlaveTats' own rules: top-level *.json in
; Data/Textures/Actors/Character/slavetats/, name + section + Body/Face/Hands/Feet area + texture,
; "default" domain). STScan rebuilds it and returns the section count; the readers scan once if needed.
Int Function STScan() Global Native
String[] Function STSections() Global Native
String[] Function STNames(String asSection) Global Native
String Function STArea(String asSection, String asName) Global Native
; The REV-150.1 male-wearable screen (Gay - * / Femboy whitelist, female-anatomy keyword denylist).
Bool Function STMaleMayWear(String asSection, String asName) Global Native
; ASCII lower-case.
String Function ToLowerAscii(String asText) Global Native
; True when SlaveTats' own cache must be rebuilt (pack files changed since DeD last rebuilt it, or no saved
; cache file); STCacheBuilt records the current pack files after a rebuild.
Bool Function STCacheStale() Global Native
Function STCacheBuilt() Global Native
; S321: the SlaveTats panel's pack JSON built natively (Papyrus pools strings case-insensitively, so JSON built in
; Papyrus can come back with True / False; it was also slow). Lists are the module's StorageUtil string lists.
String Function STSettingsJson(String[] akOffForced, String[] akOffVoluntary, String[] akStyleMakeup, String[] akStyleTattoo, Bool abObserve, Int aiPct, Bool abNarr, Bool abEnabled, Int aiColorIndex, Bool abRelease, Float afAmbientFloor, Bool abAskDesc, Bool abAutoDesc) Global Native
String Function STPackItemsJson(String asStyle, String[] akOff, String[] akStyleMakeup, String[] akStyleTattoo) Global Native
; S326: tattoo descriptions, one shared file (Data/SKSE/Plugins/DeD/TattooDescriptions.json). STDescription = custom, else
; automatic, else ""; STCustomDescription = the custom one only; STSetDescription sets (or, with "", clears) it.
String Function STDescription(String asSection, String asName) Global Native
String Function STCustomDescription(String asSection, String asName) Global Native
Bool Function STSetDescription(String asSection, String asName, String asText) Global Native
; S367: editable module texts (Data/SKSE/Plugins/DeD/ModuleTexts.json) - the player's text for a module key, or ""
; (the caller falls back to its default). Saved by the panel bridge in C++ ("text|<key>" edit rows).
String Function ModText(String asModule, String asKey) Global Native
; S327: True while a design has no custom description and was not skipped; STSkipDescription = never ask again.
Bool Function STNeedsDescription(String asSection, String asName) Global Native
Bool Function STSkipDescription(String asSection, String asName) Global Native
; S329 (step D): automatic descriptions. Queue a design (False when it has a description, is queued, or failed twice);
; Next = the ded_tattoo_describe context JSON for the next design ("" when none, or one is in flight); Done = the answer.
Bool Function STAutoDescribeQueue(String asSection, String asName) Global Native
String Function STAutoDescribeNext() Global Native
Bool Function STAutoDescribeDone(String asResponse, Int aiSuccess) Global Native
