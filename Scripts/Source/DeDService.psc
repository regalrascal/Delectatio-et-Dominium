Scriptname DeDService Hidden

; REV-113 -- DeDService Papyrus surface (spec of record:
; docs/features/service-dll.md section 1). All functions are GLOBAL on this
; one script; the DLL binds the natives. Modules never hold service state.
; Keys in the access API are the fully-qualified dotted form ("cum.present").

; ---- 1.1 registration / presence (arm-time / disarm-time) ----
bool function RegisterState(string asModuleID, string asKey, int aiValueType, bool abActorKeyed, string asDefaultSerialized) global native
; aiValueType: 0=Int, 1=Float, 2=String, 3=Bool, 4=FormID
bool function RemoveState(string asModuleID, string asKey) global native
bool function RemoveTimerRule(string asModuleID, string asRuleID) global native

; ---- 1.2 state access (typed variants; akOwner=None = module-global row) ----
bool function SetStateInt(Actor akOwner, string asKey, int aiValue) global native
bool function SetStateFloat(Actor akOwner, string asKey, float afValue) global native
bool function SetStateString(Actor akOwner, string asKey, string asValue) global native
bool function SetStateBool(Actor akOwner, string asKey, bool abValue) global native
bool function SetStateFormID(Actor akOwner, string asKey, Form akValue) global native

int function GetStateInt(Actor akOwner, string asKey, int aiDefault) global native
float function GetStateFloat(Actor akOwner, string asKey, float afDefault) global native
string function GetStateString(Actor akOwner, string asKey, string asDefault) global native
bool function GetStateBool(Actor akOwner, string asKey, bool abDefault) global native
Form function GetStateFormID(Actor akOwner, string asKey, Form akDefault) global native

bool function HasState(Actor akOwner, string asKey) global native
bool function ClearActorState(Actor akOwner, string asModuleID) global native

; ---- 1.3 timer rules (ONE tick loop; rules are data) ----
; aiPredicateClass: 0=ALWAYS, 1=STATE_BOOL_TRUE, 2=STATE_BOOL_CHANGED
bool function AddTimerRule(string asModuleID, string asRuleID, float afCadenceSec, int aiPredicateClass, Actor akPredicateOwner, string asPredicateKey, float afFailsafeSec, string asCallbackEvent) global native

; ---- 1.4 event pump ----
bool function PushEvent(string asEventName, Form akSender, int aiNumArg, float afFloatArg, string asStrArg, Form akFormArg) global native

; ---- 1.5 actor context (REV-170 Leg 3; in-memory, per-fact TTL, Papyrus-driven resolve) ----
; asFactClass: "vitals"(60s) / "summary"(1800s) / "relationships"(1800s) / "background"(1800s, unfetched at launch) / "uuidForm"(no TTL)
; Returns {"value":...,"source":...,"freshAt":...} on HIT, "" on MISS (resolve then SetActorContext; on render failure ArmActorContextCooldown).
string function GetActorContext(Actor akOwner, string asFactClass) global native
bool function SetActorContext(Actor akOwner, string asFactClass, string asValue, string asSource) global native
bool function InvalidateActorContext(Actor akOwner) global native
function ArmActorContextCooldown(Actor akOwner, string asFactClass) global native

; ---- 1.6 DDNG stale-strip guard (REV-187; spec ddng-force-strip-guard v1.2, Component 1 gate) ----
; True when the DeviousDevices SKSE plugin is present (resolved once at kDataLoaded by the DLL).
; Every Papyrus-side DD guard call no-ops when this is false (honest degradation).
bool function DDNGPresent() global native

; ---- 1.7 UI host (Magelight workstream Phase 1; docs/workstreams/magelight-ui.md 6c) ----
; True when DeDService acquired Magelight UI and created the installed modules' views.
bool function PanelAvailable() global native
; True when the module's descriptor (Data/Magelight/DeD/modules/<id>.json) was found and its required plugin is loaded.
bool function PanelModuleInstalled(string asModuleID) global native

; ---- 1.8 runtime (VR workstream V1) ----
; True on Skyrim VR (D-V5: the scene framework "Auto" resolves to OStim in VR).
bool function IsVR() global native

; ---- 1.9 the combined panel (Magelight Phase 2; docs/specs/magelight-phase2-spec.md) ----
; The DeD power's open request (akCaster None = the player). True = queued; the descriptors' routing rules
; then open the panel, hand the press to a module (claim) or refuse it. False = no panel view.
bool function OpenPanel(Actor akCaster) global native
; S448: opens the panel on asModuleID's tab asTab for akTarget (the routing rules skipped). True = queued.
bool function OpenPanelAt(string asModuleID, string asTab, Actor akTarget) global native
; A module's section data for the page (a JSON object; "module" is filled in when missing).
bool function PanelPush(string asModuleID, string asJson) global native
; Confirms a settings write: {"key":..,"value":..,"ok":true|false,"reason":".."}.
bool function PanelSettingResult(string asModuleID, string asJson) global native
; Publishes (abOn) or withdraws a routing flag for an actor: "downed", "in_scene", "locked_by_other",
; "grappling", ... Flags live in memory and drop on load: re-publish from your own state after a load.
bool function PanelSetFlag(Actor akActor, string asModuleID, string asFlag, bool abOn) global native
; The interact target the panel would use now (crosshair, else nearest living actor in range); None = none.
Actor function PanelTarget() global native

; ---- 1.10 live preview (tattoo-overhaul T2; Phantasm, optional) ----
; True when Phantasm is installed: a module may then ask the panel page for a live picture of an actor (its section
; JSON's "preview":{"actor":"<FormID>"}). PreviewRefresh redraws the open picture after the actor's look changed.
bool function PreviewAvailable() global native
function PreviewRefresh(Actor akActor) global native
; S331: take akItems off (abOn false) or put them back on (true) at once, also while the panel pauses the game
; (Papyrus UnequipItem waits until the menu closes); the open picture of akActor rebuilds.
function PreviewDress(Actor akActor, Form[] akItems, bool abOn) global native
; Requests, actions and settings from the page reach a Papyrus-only module as ModEvent "DeD_Panel_<moduleID>":
; strArg = {"type":"req|act|set|claim|closed","module":..,"target":"0x..","data":{..},"route":{..}}, sender = the target.

; ---- DeD Downed state (A3b leg 1, S338; spec docs/specs/ded-downed-a2-spec.md section 5) ----
; DeDService owns every actor's downed state; the DeD Downed module (DeDDowned.dll) writes it from its hooks, Baka's
; own downs write it through DownActor. Without the module nothing ticks (Baka recovers / releases its own downs).
; Phase: 0 None, 1 Downed (on the ground, pacified), 2 Recovering (standing, pacified). Events (ModEvents, sender =
; the actor, strArg = detail): DeD_Downed, DeD_Recovering, DeD_Recovered, DeD_PacifyEnded, DeD_TimeSkipCleared,
; DeD_RestraintChanged.
bool function IsDowned(Actor akActor) global native
bool function IsPacified(Actor akActor) global native
int function GetDownedPhase(Actor akActor) global native
Actor[] function GetDownedActors() global native
Actor[] function GetPacifiedActors() global native
bool function DownActor(Actor akVictim, Actor akAggressor, string asReason) global native
bool function RecoverActor(Actor akActor, bool abFullRescue) global native
bool function ReleaseActor(Actor akActor) global native
; S369 Y5: Panic Reset only - ReleaseActor plus the restraint (a restrained-only actor otherwise stays pacified).
bool function PanicRelease(Actor akActor) global native
; S374 (spec 27): the kind of a down - "party", "enemy", "baka", "other" or "" - and the running party defeat's role -
; "victor", "party", "third" or "". While an actor is "party", RecoverActor / ReleaseActor refuse it (the encounter lock).
; S381 AE6: the aggression in the actor's own record (0 unaggressive .. 3 frenzied; -1 = none)
int function GetRecordAggression(Actor akActor) global native
; S458: True for a person, False for a creature - the race's skeleton decides where it is certain (the game's human / beast
; skeleton = a person, the giant skeleton = a creature), else the ActorTypeNPC keyword. DeD Defeat uses the same rule.
bool function IsPerson(Actor akActor) global native
; S458: the skeleton's verdict alone: 1 = a person (the game's human / beast skeleton), 0 = a creature (the giant skeleton),
; -1 = the skeleton does not decide.
int function SkeletonClass(Actor akActor) global native
string function GetDownKind(Actor akActor) global native
string function GetEncounterRole(Actor akActor) global native
; S409: True when DeDService.dll has registered the SkyrimNet decorator get_ded_encounter_role itself
bool function IsRoleDecoratorNative() global native
; S451: DeD Defeat's who with whom (DeDDowned's settings). DefeatPairAllowed: may akDoer do asLane (sex, harass, strip,
; tattoo, makeup, tie, trade, execute, threaten, rob) to akReceiver. DefeatLaneOpen: may akDoer do it to anyone at all.
; True whenever DeD Defeat is absent or off, for the player as the doer, and for creatures. IsPairDecoratorNative: True
; when DeDService.dll registered the decorators get_ded_pair_sex / _harass / _tie / _trade itself.
bool function DefeatPairAllowed(string asLane, Actor akDoer, Actor akReceiver) global native
bool function DefeatLaneOpen(Actor akDoer, string asLane) global native
bool function IsPairDecoratorNative() global native
; S544: the gender filter - one check for every module. PersonSex: 0 a man, 1 a woman, 2 either (a futa character while "Futa
; characters count as" is on Either), -1 no answer (a creature); SexLab's own setting for a character wins. aiPair is one number
; 0 - 14 (docs/specs/global-gender-filter-plan.md section 4: 0 anyone, 1 both with women, 3 men only as the doers ...).
; PairAllowed: may akDoer do it to akReceiver (True when one of them is a creature). PairOpen: may akDoer do it to anyone at all.
; WhoAllowed: a one-body filter (0 anyone, 1 women, 2 men). PairName / PairWords: for menus / for prompts and notices.
; GenderGet / GenderSet: the filter's own values, kept in the save: "choice" (-1 = never used), "futa" (0 women, 1 men, 2 either).
int function PersonSex(Actor akActor) global native
bool function PairAllowed(int aiPair, Actor akDoer, Actor akReceiver) global native
bool function PairOpen(int aiPair, Actor akDoer) global native
bool function WhoAllowed(int aiWho, Actor akActor) global native
string function PairName(int aiPair) global native
string function PairWords(int aiPair) global native
int function GenderGet(string asKey, int aiDefault) global native
function GenderSet(string asKey, int aiValue) global native
function ScenePacifyBegin(Actor akActor) global native
function ScenePacifyEnd(Actor akActor) global native
function SetRestrained(Actor akActor, bool abOn, string asSource) global native
bool function IsRestrained(Actor akActor) global native
function SetNonViolent(Actor akActor, bool abOn) global native
bool function IsNonViolent(Actor akActor) global native
float function GetDownedTimeLeft(Actor akActor) global native
Actor function GetDownedAggressor(Actor akActor) global native
bool function IsDownedModuleActive() global native
; A3b leg 3 (S340): the one-shot Acheron migration (spec 14): DeD_MCM clears the old bridge's SNAcheron.* keys
; on the first reload with the DeD Downed module armed, then marks it done for this save.
bool function IsDownedMigrated() global native
function SetDownedMigrated() global native
; A4 leg 1 (S342, spec D-A58): with Acheron installed, DeD Downed acts only while Acheron's own "Enabled" toggle is
; off. DeD_MCM reports it on every reload (Acheron.IsProcessingDisabled).
function SetAcheronProcessing(bool abProcessing) global native
; A4 leg 3 (S344): the downed menu. Help Up in combat costs a health potion (spec D-A46 / D-A50): Use / Has return
; 0 = none, 1 = the weakest health potion (Use removes it); GetHelpUpHealingName = what the last Use spent. S345
; (D-A60): healing spells are no Help Up cost; healing a downed actor above 30% health recovers them.
; DownedKillMove: the vanilla kill move for the caster's weapon on a target on the ground (None = a plain kill).
; AllowDownedTalk: the player's next activation of that downed actor opens dialogue instead of the DeD panel (D-A47).
int function UseHelpUpHealing(Actor akHelper) global native
int function HasHelpUpHealing(Actor akHelper) global native
string function GetHelpUpHealingName() global native
; S363 (user ruling): the helper's weakest health potion goes to akTarget, who drinks it - its heal plays out; the target
; stands once real health passes 30% (DeDDowned.dll). 0 = no potion.
int function GiveHelpUpHealing(Actor akHelper, Actor akTarget) global native
Idle function DownedKillMove(Actor akCaster) global native
function AllowDownedTalk(Actor akActor) global native
; A4 leg 4d (S349): RestrainFor = SetRestrained on, freed by itself after afGameHours of game time (Baka Tie Up; a
; Downed actor tied with asSource "baka_tie" keeps its downed timer held). ResetDowned (spec D-A53): a Downed or
; Recovering actor back to the start of Downed with a full timer (DeD_Downed strArg "reset:<asWhy>").
function RestrainFor(Actor akActor, float afGameHours, string asSource) global native
bool function ResetDowned(Actor akActor, string asWhy) global native

; S365 G2: true when something solid is straight above akActor's head within 2,000 units (a roof, an overhang, a
; tree), or akActor is in an interior. False when not loaded. The cum module's rain / snow rule.
bool function IsUnderRoof(Actor akActor) global native

; S413: unpaused play seconds since the game was started (menus, alt-tab and loading do not count). Restarts with the game.
float function GetPlaySeconds() global native
; S413: pushes the end of every running effect of akSpell on akActor out to afRemainSec from now; returns how many.
; Never casts and never shortens.
int function HoldEffect(Actor akActor, Spell akSpell, float afRemainSec) global native

; S453: the button mash - a struggle game for the player (alternate LT / RT on a gamepad, the triggers on VR controllers,
; A / D on the keyboard) with the Shattered Chains HUD (Baka's Magelight view "struggle"). The game is StruggleLab's, by
; its author, used with their permission. MashStart: a token > 0 = started; -1 no HUD, -2 one is running, -3 not in a
; game. The level gap (the opponent's level minus the player's side) and strength (1.0 = normal, 0 = off) scale it.
int function MashStart(int aiBasePresses, float afSeconds, int aiLevelGap, float afStrength) global native
; 0 running, 1 the player won, 2 time ran out, 3 cancelled, -4 unknown token. A result is handed out once.
int function MashPoll(int aiToken) global native
function MashCancel(int aiToken) global native
; True while the input in use is a gamepad or a VR controller (Auto picks the button mash then).
bool function MashPreferred() global native
bool function MashAvailable() global native

; ---------- S457 the module registry (module separation, ruling D5) ----------
; A module's host quest registers on its OnInit and its alias's OnPlayerLoadGame (DeD_ModuleHost / DeD_ModuleLoadAlias),
; naming its services (comma list). Others ask HasService / ServiceHost instead of reading another module's plugin. In memory only.
bool function RegisterModule(string asModuleID, Form akHost, string asServicesCsv) global native
Form function ModuleHost(string asModuleID) global native
bool function ModuleActive(string asModuleID) global native
string[] function ModuleIDs() global native   ; the registered modules' ids, sorted
function SetService(string asService, bool abOn, Form akHost) global native
bool function HasService(string asService) global native
Form function ServiceHost(string asService) global native

; ---------- S457 L4 the SlaveTats module natives (module separation; moved from the Baka DLL) ----------
; Read SlaveTats' pack files natively, the tattoo descriptions and the editable module texts
; (Data/SKSE/Plugins/DeD/ModuleTexts.json; ModText returns "" when the player wrote no text).
Int Function STScan() Global Native
String[] Function STSections() Global Native
String[] Function STNames(String asSection) Global Native
String Function STArea(String asSection, String asName) Global Native
Bool Function STMaleMayWear(String asSection, String asName) Global Native
String Function ToLowerAscii(String asText) Global Native
Bool Function STCacheStale() Global Native
Function STCacheBuilt() Global Native
; S459: the living adults in akSubject's cell among the loaded actors (for get_ded_marks); at most 64.
Actor[] Function STCellPeers(Actor akSubject) Global Native
; S499: living adults among the loaded actors within afRadius of akCenter (akCenter excluded)
Actor[] Function STNearPeers(Actor akCenter, Float afRadius) Global Native
String Function STSettingsJson(String[] akOffForced, String[] akOffVoluntary, String[] akStyleMakeup, String[] akStyleTattoo, Bool abObserve, Int aiPct, Bool abNarr, Bool abEnabled, Int aiColorIndex, Bool abRelease, Float afAmbientFloor, Bool abAskDesc, Bool abAutoDesc, Int aiPair, Int aiPlayerTarget) Global Native
String Function STPackItemsJson(String asStyle, String[] akOff, String[] akStyleMakeup, String[] akStyleTattoo) Global Native
String Function STDescription(String asSection, String asName) Global Native
String Function STCustomDescription(String asSection, String asName) Global Native
Bool Function STSetDescription(String asSection, String asName, String asText) Global Native
String Function ModText(String asModule, String asKey) Global Native
Bool Function STNeedsDescription(String asSection, String asName) Global Native
Bool Function STSkipDescription(String asSection, String asName) Global Native
Bool Function STAutoDescribeQueue(String asSection, String asName) Global Native
String Function STAutoDescribeNext() Global Native
Bool Function STAutoDescribeDone(String asResponse, Int aiSuccess) Global Native

; ---------- S457 L4 the framework bridge for Papyrus-only modules ----------
; A module whose descriptor names a panelScript is served by DeDService: panel messages go to <panelScript>.PanelMsg,
; picks from its own views to <panelScript>.ViewPick(view, payload), a view left without a pick to ViewClosed(view).
; OpenModuleView shows one of the module's own views and runs window.<asJsFn>('<asJson>') in it (False = no such view).
bool function OpenModuleView(string asModule, string asView, string asJsFn, string asJson, bool abPause) global native
; OpenPanelAt with a mode ("picker" = the actor-bound tattoo picker).
bool function OpenPanelAtMode(string asModule, string asTab, string asMode, Actor akTarget) global native

; S457 Director Mode spike (spec section 8): fire one action the Director way. aiMode 0 = SkyrimNet's lane, target by
; name; 1 = by SkyrimNet UUID; 2 = by FormID hex; 3 = the action's executor. Console: cgf "DeDService.DirectorTest" ...
Bool Function DirectorTest(String asAction, Actor akSubject, Actor akTarget, Int aiMode) Global Native

; S467 (S466: a directed hug refused by Baka's player-target policy; the AI's own picks overruled the direction). The
; Director marks each direction it executes. DirectorDirected: akSubject's direction executed in the last 3 s - the
; action running now is the directed one (a module admits it past its consent gates). DirectorHolds: akA or akB has been in
; a direction in the last 15 s (S467b) and this is not the directed pair (akB None = a solo action, always held) - a module
; refuses its own action then.
Bool Function DirectorDirected(Actor akSubject) Global Native
Bool Function DirectorHolds(Actor akA, Actor akB) Global Native

; S467: a popup choice with a few buttons (asButtons split on "|"; "Label~subtext" adds a smaller line under a button).
; S491: it opens the Framework's choice page (styled as the DeD menu; Escape picks the last button), or the game's own
; message box when the page cannot show. One ask shows at a time; later asks wait their turn. Returns False when nothing
; was queued. The answer arrives as the mod event "DeD_Ask": strArg = asTag, numArg = the button index (0 = the first;
; -1 = the box could not be made). Any module may ask; pick a tag of your own.
Bool Function AskChoice(String asTag, String asBody, String asButtons) Global Native
; S467b: the same answer, polled: -9 = not answered yet, else the button index (-1 = no box). Each answer is read once.
Int Function AskAnswer(String asTag) Global Native
; S478: dominance (docs/specs/ded-dominance-spec.md). DomOn: the "Use the dominance score" setting. DomScore: the actor's
; score (0 when off or a child). DomEdge: A's score minus B's, plus pair terms. DomWord: "feels far above B", "feels stronger
; than B", "sees B as an equal", "feels B is above them", "is cowed by B" ("" when off). DomFeelsStronger: the edge is at least
; "Stronger by" (a dominant trait wins, a submissive one loses). DomDescribe: the breakdown for the panel. DomSetting: DeD_MCM
; pushes the settings (on, traits, rank, level, combat, gender, stronger, temper, orc, creature). DomSetTrait: 1 dominant,
; -1 submissive, 0 none (Dirty Talk sends the mod event DeD_DomTrait instead; either works).
Bool Function DomOn() Global Native
Float Function DomScore(Actor akActor) Global Native
Float Function DomEdge(Actor akA, Actor akB) Global Native
String Function DomWord(Actor akA, Actor akB) Global Native
Bool Function DomFeelsStronger(Actor akA, Actor akB) Global Native
String Function DomDescribe(Actor akActor) Global Native
Function DomSetting(String asKey, Float afValue) Global Native
Function DomSetTrait(Actor akActor, Int aiKind) Global Native
; S523 (ModuleSignals.cpp): two general signals a module may ask for; nothing runs until one does. WatchItemGiven: the mod
; event asEvent (sender = the actor, numArg = afNum) the moment akItem is created into an actor's inventory; ask again at
; every load. AliasJobs: one asEvent per filled reference alias of akQuest that carries asScript (sender = the actor,
; numArg = its Bool variables named in asVars, comma-separated, as bits: the first = 1, the second = 2, the third = 4 ...).
; Returns how many, -1 = nothing to read.
Function WatchItemGiven(Form akItem, String asEvent, Float afNum) Global Native
Int Function AliasJobs(Quest akQuest, String asScript, String asVars, String asEvent) Global Native
; S520 (body charts leg 1b, BodyChart.cpp): the per-actor chart ledger, saved with the game. asChannel = the module's
; lane ("cum", "fhu"); afStamp = the module's own clock. ChartClear: asZone "" = the whole channel. ChartExpired: the zones
; marked at least afLifetime ago. ChartJson: the panel page's "chart" object from the ledger + the module's spec ("" = bad spec).
Function ChartMark(Actor akTarget, String asChannel, String asZone, Actor akSource, Float afAmount, Float afStamp) Global Native
Function ChartClear(Actor akTarget, String asChannel, String asZone) Global Native
String[] Function ChartExpired(Actor akTarget, String asChannel, Float afNow, Float afLifetime) Global Native
String Function ChartJson(Actor akTarget, String asChannel, String asSpecJson) Global Native
; S535: who left what is in a zone, as JSON: {"names": "troll, wolf", "mixed": 1} (names = creature classes, "" = none;
; mixed = people left some too). "" = the ledger holds nobody for it. Needs no frame: safe in prompt decorators.
String Function ChartSources(Actor akTarget, String asChannel, String asZone) Global Native

; S538 (the user: followers held in "ongoing scenes" while they just stand there, so Fill Her Up refuses their animations).
; May DeD stop the scene this actor is held in? 0 = no playing scene, 1 = ambient NPC small talk DeD may stop, 2 = keep it
; (a story, guild, DLC or main quest scene, or one the player is in). Logs SCENE-FREE / SCENE-KEEP.
Int Function AmbientSceneVerdict(Actor akActor, String asWhy) Global Native

; S538, S547: frees a person from small talk for a DeD event. Returns the verdict above; 1 means the scene was stopped.
Int Function FreeForDeD(Actor akActor, String asWhy) Global
    If !akActor || akActor == Game.GetPlayer()
        Return 0
    EndIf
    Int v = FreeFromSmallTalk(akActor, asWhy)   ; S547: one rule for every module, the stop is DeDService's
    If v == 1
        Debug.Trace("[DeDService] S538 SCENE-STOPPED: " + akActor + " freed for " + asWhy + " -- S547")
    EndIf
    Return v
EndFunction

; S547 (the user: "I want smalltalk kicked out completely as something that can interrupt DeD").
; FreeFromSmallTalk: takes this person out of NPC small talk now. 0 = in no playing scene, 1 = small talk, stopped, 2 = another
; scene, left alone. HoldFromSmallTalk: while on, any small talk that takes this person is stopped within half a second; asWho
; names the holder, each holder lets go of its own. Never saved, empty after a load.
Int Function FreeFromSmallTalk(Actor akActor, String asWhy) Global Native
Function HoldFromSmallTalk(Actor akActor, Bool abOn, String asWho) Global Native
