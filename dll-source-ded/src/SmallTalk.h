#pragma once
// S538: companions freed once from the game's NPC small talk (see SmallTalk.cpp)
namespace DeD::SmallTalk
{
	// "" = ambient small talk DeD may stop; "none" = no playing scene; else why it is kept. a_out gets the scene.
	std::string Verdict(RE::Actor* a, RE::BGSScene** a_out = nullptr);
	// S547: the wider rule for people DeD is using now. Free: 0 = no playing scene, 1 = small talk (stopped when a_act), 2 = left alone.
	std::string InUse(RE::Actor* a, RE::BGSScene** a_out, bool& a_quest);
	int  Free(RE::Actor* a, const char* a_why, bool a_act);                       // game thread
	void Hold(std::uint32_t a_actor, bool a_on, const std::string& a_who);        // any thread; never saved
	void OnGameLoaded();
	void OnPreLoad();
}
