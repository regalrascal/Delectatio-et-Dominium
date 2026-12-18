#pragma once

// S523: two general signals a module can ask DeDService for. DeDService names no other mod here: the module (its Papyrus
// host) says which quest, script, variables or items, and which mod event it wants back.

namespace DeD
{
	void RegisterModuleSignalNatives(RE::BSScript::IVirtualMachine* a_vm);
}
