Scriptname DeD_ModuleLoadAlias extends ReferenceAlias
{S457 (module separation L3): the Framework's load alias for a module host quest (the PlayerRef alias of DeD_Cum.esp,
DeD_FHU.esp, DeD_SlaveTats.esp). Quest scripts get no OnPlayerLoadGame; a player alias does (the GS load-alias pattern,
REV-24). On every load it re-arms its quest's host (DeD_ModuleHost.OnModuleLoad).}

Event OnPlayerLoadGame()
    DeD_ModuleHost h = GetOwningQuest() as DeD_ModuleHost
    If h
        h.OnModuleLoad()
    Else
        Debug.Trace("[DeD] load alias on " + GetOwningQuest() + ": the quest has no DeD_ModuleHost script -- S457")
    EndIf
EndEvent
