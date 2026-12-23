// DeD3DCumFXBridge.dll -- S510, re-ported to 3D CumFX 0.6.0 in S521. Spec: docs/specs/ded-3dcumfx-bridge.md.
// Gives DeD events and per-actor controls for 3D CumFX 0.6.0, the author's own build, unchanged on disk. The bridge
// checks the DLL's SHA-256 and the bytes at every point it touches; any other build (0.5.0 included) leaves the bridge
// off (Ready() = False) and DeD's Cum module marks from the scene sources alone. Nothing of 3D CumFX is redistributed.
//
// What it does in 3D CumFX's memory (0.6.0, image base 0x180000000; found with ded-build/tools/cumfx_xref.py, S521):
//   - re-points the two calls to LF::StartShot(Actor*) (RVA 0x1A3BC0, from 0xD7B08 the climax timer and 0x11CBE2
//     HandleEvents) through a stub: a shot raises DeD_CumFX_Shot (sender = the shooter) and, while DeD's Climax Visuals
//     says "OStrands only", the shot is not started at all (SetClimaxShots(False));
//   - re-points the call to LF::MouthTaken(Man&, int) (RVA 0x150390, from 0xB7D22): the spurts that went into a mouth
//     since the last frame (the man's pending pair at *0x30F348 + 0x768 + 8 * man) raise DeD_CumFX_Mouth once they stop;
//   - re-points the two "she swallowed" calls to the mouthful's end (RVA 0x14E0F0, from 0x151AA3 "swallowed" and
//     0x151F8A "{} spurt(s): she swallowed them"): DeD_CumFX_Swallowed;
//   - reads the 4 person slots (array *0x30F328, stride 0x27C0: +0x00 in use, +0x0C RefHandle), the 4 men (array
//     *0x30F488, stride 0xA30: +0x00 in use, +0x08 FormID, +0x190 the person his spurts go into) and the goo records
//     (vector at *0x30F350 +0xE8/+0xF0, stride 0x9C: +0x11 owner slot, +0x15 alive) every 0.25 s on the main thread:
//     goo rising on a person raises DeD_CumFX_Landed once it settles, with the part it landed on; none left raises
//     DeD_CumFX_Cleared;
//   - Clear(actor) calls 3D CumFX's own "fade all of this person's goo" (RVA 0xF9F80; what ClearOnSceneEnd and the
//     heavy-scene thinning use), on the main thread;
//   - SetExternalLifetime(True) holds InfiniteGoo (int at 0x3085B8) at 1 while on, so goo neither fades nor washes off
//     by itself and DeD decides when it goes; off puts the user's value back.
// S521c, OStrands 0.8.0 (0_OStrands.dll, its own SHA-256 pin; works without 3D CumFX): its climax handler (RVA 0x4B810,
// one caller) asks the settings getter (RVA 0x63C80) for [Semen] Enabled (int at +0x1B8: 1 on, 0 off, -1 auto) at RVA
// 0x4B866. That one call goes through a stub: while SetOStrandsSemen(False) the handler reads a zeroed block, so no semen
// starts. OStrands' own settings, its menu and OStrands_User.ini are never touched; strands and drips go on.
// The part a load landed on: 3D CumFX keeps no body part per goo record, so the bridge reads it the way 3D CumFX aims:
// where his tip is against her skeleton at the shot (inside her, at her breasts, at her feet), then its [Aim] Face
// setting (the spurts turn to her face within Cone degrees of his shaft), else the bone his shaft points at.
// Log: SKSE\DeD3DCumFXBridge.log. ASCII only.
#include "PCH.h"

#include <Windows.h>
#include <bcrypt.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>

#include <spdlog/sinks/basic_file_sink.h>

namespace
{
	constexpr auto kTag = "[DeD3DCumFX]";
	constexpr auto kScript = "DeD3DCumFX";
	constexpr auto kSha256 = "72b761de3dd8922f2b3a49659e387ed20665b3660fc10465efa227ed2408e121";   // 3D CumFX 0.6.0
	constexpr auto kSha050 = "f26e7400ae822e60ac8a9ff61d1769df28c58a556df1a76840e01dc178057bb1";   // 0.5.0 (S510; no longer)

	constexpr std::uintptr_t kRvaStartShot = 0x1A3BC0;
	constexpr std::uintptr_t kRvaShotCall1 = 0x0D7B08;    // the climax timer
	constexpr std::uintptr_t kRvaShotCall2 = 0x11CBE2;    // HandleEvents: OStim / SexLab orgasms
	constexpr std::uintptr_t kRvaMouthTaken = 0x150390;   // LF::MouthTaken(Man&, int)
	constexpr std::uintptr_t kRvaMouthCall = 0x0B7D22;
	constexpr std::uintptr_t kRvaMouthEnd = 0x14E0F0;     // the mouthful's end (slot, why, bool)
	constexpr std::uintptr_t kRvaSwallowCall1 = 0x151AA3; // "swallowed"
	constexpr std::uintptr_t kRvaSwallowCall2 = 0x151F8A; // "{} spurt(s): she swallowed them"
	constexpr std::uintptr_t kRvaFadeAll = 0x0F9F80;
	constexpr std::uintptr_t kRvaWomen = 0x30F328;
	constexpr std::uintptr_t kRvaGlobs = 0x30F350;
	constexpr std::uintptr_t kRvaMen = 0x30F488;
	constexpr std::uintptr_t kRvaMouthPend = 0x30F348;    // *it + 0x768 + 8 * man: {float volume, int spurts}
	constexpr std::uintptr_t kRvaInfinite = 0x3085B8;
	constexpr std::size_t kWomen = 4;
	constexpr std::size_t kMen = 4;
	constexpr std::size_t kWomanStride = 0x27C0;
	constexpr std::size_t kManStride = 0xA30;
	constexpr std::size_t kGlobStride = 0x9C;

	constexpr auto kOsSha = "93db60ed2b322c460855b58bf3f462a9b6c40580cc5cd8f0059086f68c55855e";   // OStrands 0.8.0
	constexpr std::uintptr_t kOsRvaSettings = 0x63C80;
	constexpr std::uintptr_t kOsRvaCall = 0x4B866;
	using OsSettings_t = void* (*)();
	OsSettings_t g_osSettings = nullptr;
	std::atomic<bool> g_osReady{ false };
	std::atomic<bool> g_osSemen{ true };
	alignas(16) std::uint8_t g_osOff[0x400]{};   // all zero: [Semen] Enabled reads 0

	using StartShot_t = void (*)(RE::Actor*);
	using MouthTaken_t = void (*)(void*, int);
	using MouthEnd_t = std::uint64_t (*)(int, const char*, bool);
	using FadeAll_t = int (*)(int, int*, int*);

	std::uintptr_t g_base = 0;
	std::atomic<bool> g_ready{ false };
	std::string g_why = "not checked yet";
	std::wstring g_iniPath;
	StartShot_t g_startShot = nullptr;
	MouthTaken_t g_mouthTaken = nullptr;
	MouthEnd_t g_mouthEnd = nullptr;
	FadeAll_t g_fadeAll = nullptr;

	std::atomic<bool> g_extWanted{ false };
	std::atomic<bool> g_shotsOn{ true };
	int g_savedInfinite = -1;

	// main-thread bookkeeping (Poll and every hook run on the main thread)
	struct Track
	{
		RE::FormID fid = 0;
		int last = 0;
		int pending = 0;
		double lastRise = 0.0;
	};
	struct Mouth
	{
		RE::FormID giver = 0;
		float vol = 0.0f;
		int spurts = 0;
		double lastAt = 0.0;
		bool pending = false;
	};
	Track g_track[kWomen];
	Mouth g_mouth[kWomen];
	std::string g_shotZone[kWomen];
	double g_lastShotAt = -100.0;
	RE::FormID g_lastShooter = 0;

	// snapshot for the natives (any thread)
	std::mutex g_snapLock;
	RE::FormID g_snapFid[kWomen]{};
	int g_snapCount[kWomen]{};

	double Now()
	{
		using namespace std::chrono;
		return duration<double>(steady_clock::now().time_since_epoch()).count();
	}

	void SetupLog()
	{
		auto dir = SKSE::log::log_directory();
		if (!dir) return;
		auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>((*dir / "DeD3DCumFXBridge.log").string(), true);
		auto logger = std::make_shared<spdlog::logger>("DeD3DCumFXBridge", std::move(sink));
		logger->set_level(spdlog::level::trace);
		logger->flush_on(spdlog::level::trace);
		spdlog::set_default_logger(std::move(logger));
	}

	void SendModEvent(const char* a_name, RE::TESForm* a_sender, const std::string& a_str, float a_num)
	{
		if (auto* src = SKSE::GetModCallbackEventSource()) {
			SKSE::ModCallbackEvent ev{ RE::BSFixedString(a_name), RE::BSFixedString(a_str.c_str()), a_num, a_sender };
			src->SendEvent(&ev);
		}
	}

	// a FormID as Papyrus reads it back: signed decimal (an Int; Game.GetFormEx takes it as is)
	std::string FidArg(RE::FormID a_fid) { return std::to_string(static_cast<std::int32_t>(a_fid)); }

	std::string Sha256File(const std::wstring& a_path)
	{
		std::ifstream in(a_path, std::ios::binary);
		if (!in) return {};
		std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
		BCRYPT_ALG_HANDLE alg = nullptr;
		if (BCryptOpenAlgorithmProvider(&alg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
		unsigned char hash[32]{};
		BCRYPT_HASH_HANDLE h = nullptr;
		NTSTATUS st = BCryptCreateHash(alg, &h, nullptr, 0, nullptr, 0, 0);
		if (st == 0) st = BCryptHashData(h, data.data(), static_cast<ULONG>(data.size()), 0);
		if (st == 0) st = BCryptFinishHash(h, hash, sizeof(hash), 0);
		if (h) BCryptDestroyHash(h);
		BCryptCloseAlgorithmProvider(alg, 0);
		if (st != 0) return {};
		static const char* hex = "0123456789abcdef";
		std::string out;
		for (auto b : hash) {
			out += hex[b >> 4];
			out += hex[b & 15];
		}
		return out;
	}

	bool BytesAre(std::uintptr_t a_rva, std::initializer_list<std::uint8_t> a_bytes)
	{
		auto* p = reinterpret_cast<const std::uint8_t*>(g_base + a_rva);
		std::size_t i = 0;
		for (auto b : a_bytes) {
			if (p[i++] != b) return false;
		}
		return true;
	}

	bool CallTargets(std::uintptr_t a_site, std::uintptr_t a_target)
	{
		auto* p = reinterpret_cast<const std::uint8_t*>(g_base + a_site);
		if (p[0] != 0xE8) return false;
		std::int32_t rel;
		std::memcpy(&rel, p + 1, 4);
		return g_base + a_site + 5 + static_cast<std::intptr_t>(rel) == g_base + a_target;
	}

	// one page within +-2 GB of 3D CumFX, so a rel32 call can reach our 14-byte absolute jumps
	void* AllocStubNear(std::uintptr_t a_near)
	{
		SYSTEM_INFO si;
		GetSystemInfo(&si);
		const std::uintptr_t gran = si.dwAllocationGranularity;
		for (std::uintptr_t d = gran; d < 0x70000000; d += gran) {
			for (int sign = 0; sign < 2; ++sign) {
				const std::uintptr_t at = sign == 0 ? ((a_near - d) & ~(gran - 1)) : ((a_near + d) & ~(gran - 1));
				if (void* p = VirtualAlloc(reinterpret_cast<void*>(at), 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE)) return p;
			}
		}
		return nullptr;
	}

	std::uint8_t* WriteStub(std::uint8_t* a_at, const void* a_target)
	{
		a_at[0] = 0xFF;   // jmp qword ptr [rip+0]
		a_at[1] = 0x25;
		std::memset(a_at + 2, 0, 4);
		const auto target = reinterpret_cast<std::uintptr_t>(a_target);
		std::memcpy(a_at + 6, &target, 8);
		return a_at;
	}

	bool PatchCall(std::uintptr_t a_site, void* a_stub)
	{
		auto* p = reinterpret_cast<std::uint8_t*>(g_base + a_site);
		const auto rel = reinterpret_cast<std::intptr_t>(a_stub) - static_cast<std::intptr_t>(g_base + a_site + 5);
		if (rel < INT32_MIN || rel > INT32_MAX) return false;
		DWORD old = 0;
		if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
		const auto r32 = static_cast<std::int32_t>(rel);
		std::memcpy(p + 1, &r32, 4);
		VirtualProtect(p, 5, old, &old);
		FlushInstructionCache(GetCurrentProcess(), p, 5);
		return true;
	}

	// ---- the person slots and the men ----
	RE::Actor* SlotActor(std::size_t a_i)
	{
		const auto women = *reinterpret_cast<const std::uintptr_t*>(g_base + kRvaWomen);
		if (!women || a_i >= kWomen) return nullptr;
		const auto w = women + a_i * kWomanStride;
		if (*reinterpret_cast<const std::int32_t*>(w) == 0) return nullptr;
		const auto h = *reinterpret_cast<const std::uint32_t*>(w + 0x0C);
		if (!h) return nullptr;
		auto ref = RE::TESObjectREFR::LookupByHandle(h);
		return ref ? ref->As<RE::Actor>() : nullptr;
	}

	// S537: 3D CumFX's own log, read from where this run started; each "her mouth flooded" line is one show
	std::vector<std::string> NewShowLines()
	{
		static std::filesystem::path path;
		static std::uintmax_t at = static_cast<std::uintmax_t>(-1);
		std::vector<std::string> names;
		try {
			if (path.empty()) {
				const auto dir = SKSE::log::log_directory();
				if (!dir) return names;
				path = *dir / "3DCumFX.log";
			}
			std::error_code ec;
			const auto size = std::filesystem::file_size(path, ec);
			if (ec) return names;
			if (at == static_cast<std::uintmax_t>(-1) || size < at) {   // the first look, or a new log: start at its end
				at = size;
				return names;
			}
			if (size == at) return names;
			std::ifstream f(path, std::ios::binary);
			f.seekg(static_cast<std::streamoff>(at));
			std::string chunk(static_cast<std::size_t>(size - at), '\0');
			f.read(chunk.data(), static_cast<std::streamsize>(chunk.size()));
			const auto last = chunk.rfind('\n');
			if (last == std::string::npos) return names;   // half a line: next time
			at += last + 1;
			constexpr std::string_view head = "mouthful: ", tail = " - her mouth flooded";
			std::size_t pos = 0;
			while (pos <= last) {
				const auto end = chunk.find('\n', pos);
				const std::string_view line(chunk.data() + pos, end - pos);
				pos = end + 1;
				const auto h = line.find(head), t = line.find(tail);
				if (h != std::string_view::npos && t != std::string_view::npos && t > h + head.size())
					names.emplace_back(line.substr(h + head.size(), t - h - head.size()));
			}
		} catch (...) {
		}
		return names;
	}

	RE::FormID ManFid(std::size_t a_i)
	{
		const auto men = *reinterpret_cast<const std::uintptr_t*>(g_base + kRvaMen);
		if (!men || a_i >= kMen) return 0;
		const auto m = men + a_i * kManStride;
		if (*reinterpret_cast<const std::uint8_t*>(m) == 0) return 0;
		return *reinterpret_cast<const std::uint32_t*>(m + 0x08);
	}

	// ---- the user's [Aim] settings (3DCumFX.ini next to the DLL; read again every 10 s at most) ----
	struct Aim
	{
		bool face = true;
		bool titjob = false;
		bool footjob = true;
		float cone = 60.0f;
	};
	Aim g_aim;
	double g_aimReadAt = -100.0;

	const Aim& ReadAim()
	{
		const double now = Now();
		if (now - g_aimReadAt < 10.0) return g_aim;
		g_aimReadAt = now;
		Aim a;
		std::ifstream in(g_iniPath);
		std::string line, sec;
		while (in && std::getline(in, line)) {
			if (auto c = line.find(';'); c != std::string::npos) line.erase(c);
			auto trim = [](std::string s) {
				const auto b = s.find_first_not_of(" \t\r\n");
				if (b == std::string::npos) return std::string();
				return s.substr(b, s.find_last_not_of(" \t\r\n") - b + 1);
			};
			line = trim(line);
			if (line.empty()) continue;
			if (line.front() == '[') {
				sec = line;
				continue;
			}
			if (sec != "[Aim]") continue;
			const auto eq = line.find('=');
			if (eq == std::string::npos) continue;
			const auto k = trim(line.substr(0, eq));
			const auto v = trim(line.substr(eq + 1));
			const float f = static_cast<float>(std::atof(v.c_str()));
			if (k == "Face") a.face = f != 0.0f;
			else if (k == "Titjob") a.titjob = f != 0.0f;
			else if (k == "Footjob") a.footjob = f != 0.0f;
			else if (k == "Cone" && f > 0.0f) a.cone = f;
		}
		g_aim = a;
		return g_aim;
	}

	// ---- the part a load lands on (DeD's Cum places: face, chest, belly, vagina, rectum, butt, thighs, feet, hands) ----
	bool Bone(RE::Actor* a_actor, const char* a_name, RE::NiPoint3& a_out)
	{
		auto* root = a_actor ? a_actor->Get3D(false) : nullptr;
		if (!root) return false;
		auto* node = root->GetObjectByName(RE::BSFixedString(a_name));
		if (!node) return false;
		a_out = node->world.translate;
		return true;
	}

	bool Mid(RE::Actor* a_actor, const char* a_l, const char* a_r, RE::NiPoint3& a_out)
	{
		RE::NiPoint3 l, r;
		const bool hl = Bone(a_actor, a_l, l), hr = Bone(a_actor, a_r, r);
		if (hl && hr) a_out = (l + r) * 0.5f;
		else if (hl) a_out = l;
		else if (hr) a_out = r;
		return hl || hr;
	}

	bool Tip(RE::Actor* a_man, RE::NiPoint3& a_tip, RE::NiPoint3& a_dir)
	{
		static const char* tips[] = { "NPC Genitals06 [Gen06]", "NPC Genitals05 [Gen05]", "NPC Genitals04 [Gen04]" };
		bool found = false;
		for (auto* t : tips) {
			if (Bone(a_man, t, a_tip)) {
				found = true;
				break;
			}
		}
		if (!found) return false;
		RE::NiPoint3 base;
		if (!Bone(a_man, "NPC Genitals01 [Gen01]", base)) return false;
		a_dir = a_tip - base;
		const float len = a_dir.Length();
		if (len < 0.01f) return false;
		a_dir = a_dir / len;
		return true;
	}

	std::string ZoneFor(RE::Actor* a_man, RE::Actor* a_her, std::string& a_how)
	{
		RE::NiPoint3 tip, dir;
		if (!a_man || !a_her || !Tip(a_man, tip, dir)) {
			a_how = "no tip bone";
			return {};
		}
		const bool male = a_her->GetActorBase() && a_her->GetActorBase()->GetSex() == RE::SEX::kMale;
		struct P
		{
			const char* zone;
			RE::NiPoint3 at;
			bool has;
		};
		std::vector<P> pts;
		auto add = [&](const char* z, bool h, const RE::NiPoint3& at) {
			if (h) pts.push_back({ z, at, true });
		};
		RE::NiPoint3 head, chest, belly, pelvis, opening, butt, thighL, thighR, footL, footR, handL, handR;
		const bool hHead = Bone(a_her, "NPC Head [Head]", head);
		bool hChest = Mid(a_her, "NPC L Breast", "NPC R Breast", chest);
		if (!hChest) hChest = Bone(a_her, "NPC Spine2 [Spn2]", chest);
		bool hBelly = Bone(a_her, "NPC Spine1 [Spn1]", belly);
		if (!hBelly) hBelly = Bone(a_her, "NPC Spine [Spn0]", belly);
		const bool hPelvis = Bone(a_her, "NPC Pelvis [Pelv]", pelvis);
		bool hOpening = Bone(a_her, "VaginaB1", opening);
		if (!hOpening) hOpening = Bone(a_her, "Clitoral1", opening);
		const bool hButt = Mid(a_her, "NPC L Butt", "NPC R Butt", butt);
		RE::NiPoint3 a1, a2;
		const bool hThL = Bone(a_her, "NPC L Thigh [LThg]", a1) && Bone(a_her, "NPC L Calf [LClf]", a2);
		if (hThL) thighL = (a1 + a2) * 0.5f;
		const bool hThR = Bone(a_her, "NPC R Thigh [RThg]", a1) && Bone(a_her, "NPC R Calf [RClf]", a2);
		if (hThR) thighR = (a1 + a2) * 0.5f;
		const bool hFL = Bone(a_her, "NPC L Foot [Lft ]", footL), hFR = Bone(a_her, "NPC R Foot [Rft ]", footR);
		const bool hHL = Bone(a_her, "NPC L Hand [LHnd]", handL), hHR = Bone(a_her, "NPC R Hand [RHnd]", handR);
		const Aim& aim = ReadAim();

		// 1. his tip inside her (3D CumFX holds the spurts back there: the creampie)
		if (!male && (hOpening || hPelvis || hButt)) {
			const float dv = hOpening ? tip.GetDistance(opening) : (hPelvis ? tip.GetDistance(pelvis) : 1e9f);
			const float da = hButt ? tip.GetDistance(butt) : 1e9f;
			if (std::min(dv, da) < 10.0f) {
				a_how = std::format("tip inside her ({:.1f} u from the front, {:.1f} from the back)", dv, da);
				return dv <= da ? "vagina" : "rectum";
			}
		}
		// 2. a titjob: at her breasts
		if (hChest && tip.GetDistance(chest) < 12.0f) {
			a_how = std::format("tip at her breasts ({:.1f} u), [Aim] Titjob {}", tip.GetDistance(chest), aim.titjob);
			return aim.titjob ? "face" : "chest";
		}
		// 3. a footjob: at her feet
		const float dFoot = std::min(hFL ? tip.GetDistance(footL) : 1e9f, hFR ? tip.GetDistance(footR) : 1e9f);
		if (dFoot < 12.0f) {
			a_how = std::format("tip at her feet ({:.1f} u), [Aim] Footjob {}", dFoot, aim.footjob);
			return "feet";
		}
		// 4. the face aim: within Cone degrees of his shaft
		if (aim.face && hHead) {
			auto toHead = head - tip;
			const float d = toHead.Length();
			if (d > 0.01f && d < 120.0f) {
				const float cosang = std::clamp(dir.Dot(toHead / d), -1.0f, 1.0f);
				const float deg = std::acos(cosang) * 57.29578f;
				if (deg <= aim.cone) {
					a_how = std::format("[Aim] Face: her head {:.0f} deg off his shaft (Cone {:.0f}), {:.0f} u", deg, aim.cone, d);
					return "face";
				}
			}
		}
		// 5. the part his shaft points at
		add("face", hHead, head);
		add("chest", hChest, chest);
		add("belly", hBelly, belly);
		add(male ? "belly" : "vagina", hOpening || hPelvis, hOpening ? opening : pelvis);
		add("butt", hButt, butt);
		add("thighs", hThL, thighL);
		add("thighs", hThR, thighR);
		add("feet", hFL, footL);
		add("feet", hFR, footR);
		add("hands", hHL, handL);
		add("hands", hHR, handR);
		const char* best = nullptr;
		float bestScore = 1e9f;
		for (auto& p : pts) {
			const auto rel = p.at - tip;
			const float t = rel.Dot(dir);
			const float perp = (rel - dir * t).Length();
			const float score = t > 0.0f ? perp + 0.1f * t : rel.Length() + 40.0f;
			if (score < bestScore) {
				bestScore = score;
				best = p.zone;
			}
		}
		if (!best) {
			a_how = "none of her bones found";
			return {};
		}
		a_how = std::format("his shaft points at her {} (score {:.1f})", best, bestScore);
		return best;
	}

	// the man nearest her whose spurts these are (the hand spray, the climax timer): 3D CumFX's own men first
	RE::Actor* NearestMan(RE::Actor* a_her)
	{
		RE::Actor* best = nullptr;
		float bestD = 1e9f;
		for (std::size_t i = 0; i < kMen; ++i) {
			const auto fid = ManFid(i);
			auto* m = fid ? RE::TESForm::LookupByID<RE::Actor>(fid) : nullptr;
			if (!m || m == a_her) continue;
			RE::NiPoint3 tip, dir, her;
			if (!Tip(m, tip, dir) || !Bone(a_her, "NPC Spine1 [Spn1]", her)) continue;
			const float d = tip.GetDistance(her);
			if (d < bestD) {
				bestD = d;
				best = m;
			}
		}
		return best;
	}

	// ---- hooks (all on the main thread: 3D CumFX's frame) ----
	void HookStartShot(RE::Actor* a_shooter)
	{
		if (!g_shotsOn) {
			SKSE::log::info("{} SHOT held back: {} ({:08X}) - DeD's Climax Visuals is OStrands only (S521).", kTag,
				a_shooter ? a_shooter->GetDisplayFullName() : "none", a_shooter ? a_shooter->GetFormID() : 0);
			return;
		}
		g_startShot(a_shooter);
		if (!a_shooter) return;
		g_lastShotAt = Now();
		g_lastShooter = a_shooter->GetFormID();
		for (std::size_t i = 0; i < kWomen; ++i) {   // the part each person in 3D CumFX's care would get from this shot
			g_shotZone[i].clear();
			auto* her = SlotActor(i);
			if (!her || her == a_shooter) continue;
			std::string how;
			g_shotZone[i] = ZoneFor(a_shooter, her, how);
			SKSE::log::info("{} SHOT zone for {} ({:08X}): {} - {} (S521).", kTag, her->GetDisplayFullName(), her->GetFormID(),
				g_shotZone[i].empty() ? "unknown" : g_shotZone[i], how);
		}
		SKSE::log::info("{} SHOT: {} ({:08X}) - DeD_CumFX_Shot sent (S510).", kTag, a_shooter->GetDisplayFullName(), a_shooter->GetFormID());
		SendModEvent("DeD_CumFX_Shot", a_shooter, "", 0.0f);
	}

	void HookMouthTaken(void* a_man, int a_idx)
	{
		if (a_man && a_idx >= 0 && a_idx < static_cast<int>(kMen)) {
			const auto pendBase = *reinterpret_cast<const std::uintptr_t*>(g_base + kRvaMouthPend);
			if (pendBase) {
				const auto* pend = reinterpret_cast<const std::uint8_t*>(pendBase + 0x768 + 8 * static_cast<std::uintptr_t>(a_idx));
				float vol;
				std::int32_t spurts;
				std::memcpy(&vol, pend, 4);
				std::memcpy(&spurts, pend + 4, 4);
				const auto man = reinterpret_cast<std::uintptr_t>(a_man);
				const int slot = *reinterpret_cast<const std::int32_t*>(man + 0x190);
				if ((spurts > 0 || vol > 0.0f) && slot >= 0 && slot < static_cast<int>(kWomen)) {
					auto& m = g_mouth[slot];
					m.giver = *reinterpret_cast<const std::uint32_t*>(man + 0x08);
					m.vol += vol > 0.0f ? vol : 0.0f;
					m.spurts += spurts > 0 ? spurts : 0;
					m.lastAt = Now();
					m.pending = true;
				}
			}
		}
		g_mouthTaken(a_man, a_idx);
	}

	std::uint64_t HookSwallow(int a_slot, const char* a_why, bool a_flag)
	{
		if (a_slot >= 0 && a_slot < static_cast<int>(kWomen)) {
			if (auto* her = SlotActor(static_cast<std::size_t>(a_slot))) {
				const auto giver = g_mouth[a_slot].giver;
				SKSE::log::info("{} SWALLOWED: {} ({:08X}) - '{}', his {:08X} - DeD_CumFX_Swallowed sent (S521).", kTag,
					her->GetDisplayFullName(), her->GetFormID(), a_why ? a_why : "", giver);
				SendModEvent("DeD_CumFX_Swallowed", her, FidArg(giver), 0.0f);
			}
		}
		return g_mouthEnd(a_slot, a_why, a_flag);
	}

	void* HookOsSettings()
	{
		void* s = g_osSettings();
		return g_osSemen.load() ? s : static_cast<void*>(g_osOff);
	}

	void InstallOStrands()
	{
		HMODULE mod = GetModuleHandleW(L"0_OStrands.dll");
		if (!mod) {
			SKSE::log::info("{} OStrands is not loaded (S521c).", kTag);
			return;
		}
		wchar_t path[MAX_PATH]{};
		GetModuleFileNameW(mod, path, MAX_PATH);
		const auto sha = Sha256File(path);
		if (sha != kOsSha) {
			SKSE::log::warn("{} 0_OStrands.dll sha256 {} is not 0.8.0's ({}) - DeD cannot hold its semen back (S521c).", kTag, sha, kOsSha);
			return;
		}
		const auto base = reinterpret_cast<std::uintptr_t>(mod);
		auto* site = reinterpret_cast<std::uint8_t*>(base + kOsRvaCall);
		static constexpr std::uint8_t expect[] = { 0xE8, 0x15, 0x84, 0x01, 0x00, 0x8B, 0x90, 0xB8, 0x01, 0x00, 0x00, 0x85, 0xD2 };
		auto* page = std::memcmp(site, expect, sizeof(expect)) == 0 ? static_cast<std::uint8_t*>(AllocStubNear(base)) : nullptr;
		if (!page) {
			SKSE::log::warn("{} OStrands 0.8.0 in memory is not as expected, or no memory near it - its semen stays its own (S521c).", kTag);
			return;
		}
		g_osSettings = reinterpret_cast<OsSettings_t>(base + kOsRvaSettings);
		auto* stub = WriteStub(page, reinterpret_cast<const void*>(&HookOsSettings));
		FlushInstructionCache(GetCurrentProcess(), page, 16);
		const auto rel = reinterpret_cast<std::intptr_t>(stub) - static_cast<std::intptr_t>(base + kOsRvaCall + 5);
		DWORD old = 0;
		if (rel < INT32_MIN || rel > INT32_MAX || !VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old)) {
			SKSE::log::warn("{} the OStrands hook could not be written (S521c).", kTag);
			return;
		}
		const auto r32 = static_cast<std::int32_t>(rel);
		std::memcpy(site + 1, &r32, 4);
		VirtualProtect(site, 5, old, &old);
		FlushInstructionCache(GetCurrentProcess(), site, 5);
		g_osReady = true;
		SKSE::log::info("{} OStrands 0.8.0 found at {:X} (sha256 matches) - its climax semen is under DeD's Climax Visuals - OSTRANDS READY (S521c).", kTag, base);
	}

	void Install()
	{
		HMODULE mod = GetModuleHandleW(L"3DCumFX.dll");
		if (!mod) {
			g_why = "3D CumFX is not loaded";
			SKSE::log::info("{} 3DCumFX.dll is not loaded - the bridge stays off (S521).", kTag);
			return;
		}
		g_base = reinterpret_cast<std::uintptr_t>(mod);
		wchar_t path[MAX_PATH]{};
		GetModuleFileNameW(mod, path, MAX_PATH);
		g_iniPath = (std::filesystem::path(path).parent_path() / L"3DCumFX.ini").wstring();
		const auto sha = Sha256File(path);
		if (sha != kSha256) {
			g_why = sha == kSha050 ? "3D CumFX 0.5.0 is loaded - DeD needs 0.6.0" : "this 3D CumFX build is not 0.6.0 (sha256 " + sha + ")";
			SKSE::log::warn("{} 3DCumFX.dll sha256 {} is not 0.6.0's ({}) - the bridge stays off (S521).", kTag, sha, kSha256);
			return;
		}
		const bool bytesOk = BytesAre(kRvaStartShot, { 0x48, 0x85, 0xC9, 0x0F, 0x84 }) &&
		                     BytesAre(kRvaFadeAll, { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x54, 0x24, 0x10 }) &&
		                     BytesAre(kRvaMouthTaken, { 0x83, 0xFA, 0x03, 0x0F, 0x87 }) &&
		                     BytesAre(kRvaMouthEnd, { 0x40, 0x55, 0x56, 0x57, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57 }) &&
		                     CallTargets(kRvaShotCall1, kRvaStartShot) && CallTargets(kRvaShotCall2, kRvaStartShot) &&
		                     CallTargets(kRvaMouthCall, kRvaMouthTaken) &&
		                     CallTargets(kRvaSwallowCall1, kRvaMouthEnd) && CallTargets(kRvaSwallowCall2, kRvaMouthEnd);
		if (!bytesOk) {
			g_why = "3D CumFX 0.6.0 in memory does not look as expected";
			SKSE::log::warn("{} 3D CumFX 0.6.0's code in memory is not what the bridge expects (another mod patched it?) - the bridge stays off (S521).", kTag);
			return;
		}
		auto* page = static_cast<std::uint8_t*>(AllocStubNear(g_base));
		if (!page) {
			g_why = "no memory near 3D CumFX for the hooks";
			SKSE::log::warn("{} no memory within 2 GB of 3D CumFX for the hooks - the bridge stays off (S521).", kTag);
			return;
		}
		auto* stubShot = WriteStub(page, reinterpret_cast<const void*>(&HookStartShot));
		auto* stubMouth = WriteStub(page + 16, reinterpret_cast<const void*>(&HookMouthTaken));
		auto* stubSwallow = WriteStub(page + 32, reinterpret_cast<const void*>(&HookSwallow));
		FlushInstructionCache(GetCurrentProcess(), page, 48);

		g_startShot = reinterpret_cast<StartShot_t>(g_base + kRvaStartShot);
		g_mouthTaken = reinterpret_cast<MouthTaken_t>(g_base + kRvaMouthTaken);
		g_mouthEnd = reinterpret_cast<MouthEnd_t>(g_base + kRvaMouthEnd);
		g_fadeAll = reinterpret_cast<FadeAll_t>(g_base + kRvaFadeAll);
		if (!PatchCall(kRvaShotCall1, stubShot) || !PatchCall(kRvaShotCall2, stubShot)) {
			g_why = "the shot hook could not be written";
			SKSE::log::warn("{} the shot hook could not be written - the bridge stays off (S521).", kTag);
			return;
		}
		const bool mouthOk = PatchCall(kRvaMouthCall, stubMouth);
		const bool swallowOk = PatchCall(kRvaSwallowCall1, stubSwallow) && PatchCall(kRvaSwallowCall2, stubSwallow);
		g_why = "ready";
		g_ready = true;
		SKSE::log::info("{} 3D CumFX 0.6.0 found at {:X} (sha256 matches); shot hook on both call sites, mouth hook {}, swallow hooks {}, goo watch every 0.25 s; aim from {} - BRIDGE READY (S521).",
			kTag, g_base, mouthOk, swallowOk, std::filesystem::path(g_iniPath).string());
	}

	void ApplyLifetime()
	{
		auto* inf = reinterpret_cast<std::int32_t*>(g_base + kRvaInfinite);
		if (g_extWanted) {
			if (*inf == 0) {
				if (g_savedInfinite < 0) SKSE::log::info("{} external lifetime ON: InfiniteGoo held at 1 (the user's 0 kept to put back); DeD decides when goo goes (S510).", kTag);
				g_savedInfinite = 0;
				*inf = 1;
			}
		} else if (g_savedInfinite >= 0) {
			if (*inf == 1) *inf = g_savedInfinite;
			SKSE::log::info("{} external lifetime OFF: InfiniteGoo back to {} (S510).", kTag, g_savedInfinite);
			g_savedInfinite = -1;
		}
	}

	void Poll()
	{
		if (!g_ready) return;
		ApplyLifetime();
		const auto women = *reinterpret_cast<const std::uintptr_t*>(g_base + kRvaWomen);
		const auto globs = *reinterpret_cast<const std::uintptr_t*>(g_base + kRvaGlobs);
		if (!women || !globs) return;
		int counts[kWomen]{};
		const auto b = *reinterpret_cast<const std::uintptr_t*>(globs + 0xE8);
		const auto e = *reinterpret_cast<const std::uintptr_t*>(globs + 0xF0);
		if (b && e > b && (e - b) % kGlobStride == 0 && (e - b) / kGlobStride < 200000) {
			for (auto g = b; g < e; g += kGlobStride) {
				const auto alive = *reinterpret_cast<const std::uint8_t*>(g + 0x15);
				const auto owner = *reinterpret_cast<const std::uint8_t*>(g + 0x11);
				if (alive && owner < kWomen) ++counts[owner];
			}
		}
		const double now = Now();
		RE::FormID fids[kWomen]{};
		for (const auto& name : NewShowLines()) {   // S537: she showed her mouthful
			RE::Actor* her = nullptr;
			std::size_t slot = 0;
			for (std::size_t i = 0; i < kWomen && !her; ++i)
				if (auto* a = SlotActor(i); a && a->GetDisplayFullName() && name == a->GetDisplayFullName()) {
					her = a;
					slot = i;
				}
			if (!her) {
				SKSE::log::info("{} SHOWN: 3D CumFX says '{}' showed a mouthful, but no person slot has that name - nothing sent (S537).", kTag, name);
				continue;
			}
			SKSE::log::info("{} SHOWN: {} ({:08X}) shows the mouthful, his {:08X} - DeD_CumFX_Shown sent (S537).", kTag,
				her->GetDisplayFullName(), her->GetFormID(), g_mouth[slot].giver);
			SendModEvent("DeD_CumFX_Shown", her, FidArg(g_mouth[slot].giver), 0.0f);
		}
		for (std::size_t i = 0; i < kWomen; ++i) {
			auto* a = SlotActor(i);
			const RE::FormID fid = a ? a->GetFormID() : 0;
			fids[i] = fid;
			auto& t = g_track[i];
			if (t.fid != fid) {
				t = Track{};
				t.fid = fid;
				g_mouth[i] = Mouth{};
				g_shotZone[i].clear();
			}
			if (!a) continue;
			// her mouth: the spurts stopped coming for a second
			auto& m = g_mouth[i];
			if (m.pending && now - m.lastAt >= 1.0) {
				SKSE::log::info("{} MOUTH: {} ({:08X}) took {} spurt(s) ({:.2f} u^3) from {:08X} - DeD_CumFX_Mouth sent (S521).", kTag,
					a->GetDisplayFullName(), fid, m.spurts, m.vol, m.giver);
				SendModEvent("DeD_CumFX_Mouth", a, FidArg(m.giver), m.vol);
				m.pending = false;
				m.vol = 0.0f;
				m.spurts = 0;
			}
			const int c = counts[i];
			if (c > t.last) {
				t.pending += c - t.last;
				t.lastRise = now;
			}
			if (t.pending > 0 && now - t.lastRise >= 1.5) {
				const bool fromShot = now - g_lastShotAt < 20.0;
				RE::Actor* man = fromShot ? RE::TESForm::LookupByID<RE::Actor>(g_lastShooter) : NearestMan(a);
				std::string zone, how = "the part read at the shot";
				if (fromShot && !g_shotZone[i].empty()) zone = g_shotZone[i];
				else zone = ZoneFor(man, a, how);
				if (now - m.lastAt < 6.0 && m.giver && (!man || man->GetFormID() == m.giver)) {
					zone = "mouth";
					how = "her mouth took his spurts";
				}
				const auto src = std::string(fromShot ? "shot" : "other") + "|" + FidArg(man ? man->GetFormID() : 0) + "|" + zone;
				SKSE::log::info("{} LANDED: {} ({:08X}) +{} goo ({} on them now) - {} ({}) - DeD_CumFX_Landed sent (S521).", kTag,
					a->GetDisplayFullName(), fid, t.pending, c, src, how);
				SendModEvent("DeD_CumFX_Landed", a, src, static_cast<float>(t.pending));
				t.pending = 0;
			}
			if (t.last > 0 && c == 0) {
				SKSE::log::info("{} CLEARED: {} ({:08X}) has no goo left - DeD_CumFX_Cleared sent (S510).", kTag, a->GetDisplayFullName(), fid);
				SendModEvent("DeD_CumFX_Cleared", a, "", 0.0f);
			}
			t.last = c;
		}
		std::scoped_lock lk(g_snapLock);
		for (std::size_t i = 0; i < kWomen; ++i) {
			g_snapFid[i] = fids[i];
			g_snapCount[i] = counts[i];
		}
	}

	void StartPolling()
	{
		static std::atomic<bool> started{ false };
		if (started.exchange(true)) return;
		std::thread([]() {
			for (;;) {
				std::this_thread::sleep_for(std::chrono::milliseconds(250));
				if (g_ready) SKSE::GetTaskInterface()->AddTask([]() { Poll(); });
			}
		}).detach();
	}

	int SlotOf(RE::FormID a_fid)
	{
		std::scoped_lock lk(g_snapLock);
		for (std::size_t i = 0; i < kWomen; ++i)
			if (a_fid && g_snapFid[i] == a_fid) return static_cast<int>(i);
		return -1;
	}

	void FadeSlotOnMain(int a_slot, RE::FormID a_fid, const char* a_why)
	{
		SKSE::GetTaskInterface()->AddTask([a_slot, a_fid, a_why]() {
			if (!g_ready) return;
			auto* a = SlotActor(static_cast<std::size_t>(a_slot));
			if (!a || a->GetFormID() != a_fid) return;   // the slot moved on meanwhile
			int x = 0, ropes = 0;
			const int n = g_fadeAll(a_slot, &x, &ropes);
			SKSE::log::info("{} CLEAR ({}): {} ({:08X}) slot {} - 3D CumFX fades {} goo, {} rope(s) (S510).", kTag, a_why, a->GetDisplayFullName(), a_fid, a_slot, n, ropes);
		});
	}

	// ---- Papyrus: Scriptname DeD3DCumFX Hidden, all Global Native ----
	bool Ready(RE::StaticFunctionTag*) { return g_ready; }
	RE::BSFixedString Status(RE::StaticFunctionTag*) { return RE::BSFixedString(g_why.c_str()); }

	std::int32_t GooCount(RE::StaticFunctionTag*, RE::Actor* a_actor)
	{
		if (!a_actor || !g_ready) return 0;
		const int s = SlotOf(a_actor->GetFormID());
		if (s < 0) return 0;
		std::scoped_lock lk(g_snapLock);
		return g_snapCount[s];
	}

	bool Clear(RE::StaticFunctionTag*, RE::Actor* a_actor)
	{
		if (!a_actor || !g_ready) return false;
		const int s = SlotOf(a_actor->GetFormID());
		if (s < 0) return false;
		FadeSlotOnMain(s, a_actor->GetFormID(), "DeD");
		return true;
	}

	void ClearAll(RE::StaticFunctionTag*)
	{
		if (!g_ready) return;
		std::scoped_lock lk(g_snapLock);
		for (std::size_t i = 0; i < kWomen; ++i)
			if (g_snapFid[i]) FadeSlotOnMain(static_cast<int>(i), g_snapFid[i], "DeD, everyone");
	}

	void SetExternalLifetime(RE::StaticFunctionTag*, bool a_on)
	{
		if (g_extWanted.exchange(a_on) != a_on) SKSE::log::info("{} SetExternalLifetime({}) from DeD (S510).", kTag, a_on);
	}

	void SetClimaxShots(RE::StaticFunctionTag*, bool a_on)
	{
		if (g_shotsOn.exchange(a_on) != a_on) SKSE::log::info("{} SetClimaxShots({}) from DeD's Climax Visuals (S521).", kTag, a_on);
	}

	void SetOStrandsSemen(RE::StaticFunctionTag*, bool a_on)
	{
		if (g_osSemen.exchange(a_on) != a_on) SKSE::log::info("{} SetOStrandsSemen({}) from DeD's Climax Visuals, OStrands hooked {} (S521c).", kTag, a_on, g_osReady.load());
	}

	bool OStrandsReady(RE::StaticFunctionTag*) { return g_osReady; }

	bool HasOStrands(RE::StaticFunctionTag*) { return GetModuleHandleW(L"0_OStrands.dll") != nullptr; }

	bool RegisterNatives(RE::BSScript::IVirtualMachine* a_vm)
	{
		a_vm->RegisterFunction("Ready", kScript, Ready, true);
		a_vm->RegisterFunction("Status", kScript, Status, true);
		a_vm->RegisterFunction("GooCount", kScript, GooCount, true);
		a_vm->RegisterFunction("Clear", kScript, Clear, true);
		a_vm->RegisterFunction("ClearAll", kScript, ClearAll, true);
		a_vm->RegisterFunction("SetExternalLifetime", kScript, SetExternalLifetime, true);
		a_vm->RegisterFunction("SetClimaxShots", kScript, SetClimaxShots, true);
		a_vm->RegisterFunction("HasOStrands", kScript, HasOStrands, true);
		a_vm->RegisterFunction("SetOStrandsSemen", kScript, SetOStrandsSemen, true);
		a_vm->RegisterFunction("OStrandsReady", kScript, OStrandsReady, true);
		SKSE::log::info("{} 10 natives registered on {} (no frame wait) (S521).", kTag, kScript);
		return true;
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse);
	SetupLog();
	SKSE::log::info("{} loaded (S521: the DeD bridge for 3D CumFX 0.6.0 - shot / landed with the part / mouth / swallowed / cleared events, per-actor clear, DeD-owned lifetime, climax shots on/off).", kTag);
	SKSE::GetPapyrusInterface()->Register(RegisterNatives);
	SKSE::GetMessagingInterface()->RegisterListener([](SKSE::MessagingInterface::Message* a_msg) {
		if (a_msg->type == SKSE::MessagingInterface::kPostLoad) { Install(); InstallOStrands(); }
		if (a_msg->type == SKSE::MessagingInterface::kDataLoaded) StartPolling();
		if (a_msg->type == SKSE::MessagingInterface::kPostLoadGame || a_msg->type == SKSE::MessagingInterface::kNewGame) {
			for (auto& t : g_track) t = Track{};   // 3D CumFX drops all goo at a load
			for (auto& m : g_mouth) m = Mouth{};
		}
	});
	return true;
}
