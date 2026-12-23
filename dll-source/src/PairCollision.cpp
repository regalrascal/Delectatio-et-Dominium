#include "PairCollision.h"

#include <array>
#include <atomic>
#include <fstream>
#include <mutex>
#include <string>

// S496 Pair alignment Phase 1 (spike) - see PairCollision.h.
//
// Why: the alignment log proved (pair 3, the Flirt) that the bumper shrink in SetActorNoCharCollision leaves the
// main controller shapes colliding (filter bit CharController-vs-CharController = 1): a close pair pushes the
// unpinned actor (the player) back out of place.
// How: the hkpCollidableCollidableFilter vfunc IsCollisionEnabled of bhkCollisionFilter (VTABLE[1], index 1) is
// wrapped. When BOTH collidables are on the CharController layer and both belong to actors in the scene set,
// it answers false; every other query goes to the original filter untouched.
// The scene set is a fixed table of slots read lock-free (the filter runs on physics threads); writers lock.

namespace {
    constexpr std::size_t kSlots = 16;

    struct Slot {
        std::atomic<RE::FormID>    id{ 0 };
        std::atomic<std::uint32_t> hits{ 0 };
    };

    std::array<Slot, kSlots>   g_slots;
    std::atomic<std::uint32_t> g_count{ 0 };
    std::mutex                 g_writeLock;
    bool                       g_on = false;
    std::atomic<bool>          g_live{ true };   // S537: the kit can pause the filter for an A/B round
    bool                       g_installed = false;

    // S524: CommonLib declares this vfunc as "bool f(a, b)", but Havok returns an hkBool OBJECT, which the x64 ABI
    // hands back through a hidden pointer: the real call is (this, hkBool* ret, a, b) and rax = ret. With the plain
    // signature our a / b were the return slot and the first collidable, so nothing ever matched: every S496 log says
    // "0 controller contacts were skipped". The hook now passes all four registers through untouched and reads the
    // convention off the original's own answer (rax == the second argument = hidden pointer) before it uses any of them.
    using IsEnabled_t = std::uint64_t (*)(RE::hkpCollidableCollidableFilter*, std::uintptr_t, std::uintptr_t, std::uintptr_t);
    REL::Relocation<IsEnabled_t> g_original;
    enum : int { kUnknown = 0, kHiddenReturn = 1, kPlainBool = 2 };
    std::atomic<int>           g_abi{ kUnknown };
    std::atomic<std::uint32_t> g_probeCalls{ 0 };
    std::atomic<std::uint32_t> g_ctrlPairs{ 0 };   // controller-vs-controller questions seen while a scene set exists

    bool ReadSwitch() {
        bool v = false;
        try {
            std::ifstream f("Data/SKSE/Plugins/SNBaka_Debug.ini");
            std::string line;
            while (f && std::getline(f, line)) {
                std::string t;
                for (const char c : line) {
                    if (c != ' ' && c != '\t' && c != '\r') t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                }
                constexpr std::string_view key = "bpaircollisionfilter=";
                if (t.rfind(key, 0) == 0) v = t.size() > key.size() && t[key.size()] == '1';
            }
        } catch (...) {
            v = false;
        }
        return v;
    }

    Slot* Find(RE::FormID id) noexcept {
        if (!id) return nullptr;
        for (auto& s : g_slots) {
            if (s.id.load(std::memory_order_acquire) == id) return &s;
        }
        return nullptr;
    }

    bool IsCharController(const RE::hkpCollidable& c) noexcept {
        return c.GetCollisionLayer() == RE::COL_LAYER::kCharController;
    }

    // S524: the ragdoll bones of a living actor too (some collision layer tables let them push a controller).
    bool IsBodyLayer(const RE::hkpCollidable& c) {
        const auto l = c.GetCollisionLayer();
        return l == RE::COL_LAYER::kCharController || l == RE::COL_LAYER::kBiped || l == RE::COL_LAYER::kDeadBip || l == RE::COL_LAYER::kBipedNoCC;
    }

    // True when both belong to the scene set (and counts it).
    bool BothInScene(const RE::hkpCollidable& a_a, const RE::hkpCollidable& a_b) {
        if (!(IsCharController(a_a) && IsBodyLayer(a_b)) && !(IsCharController(a_b) && IsBodyLayer(a_a))) return false;
        g_ctrlPairs.fetch_add(1, std::memory_order_relaxed);
        auto* ra = RE::TESHavokUtilities::FindCollidableRef(a_a);
        auto* rb = RE::TESHavokUtilities::FindCollidableRef(a_b);
        if (!ra || !rb || ra == rb) return false;
        Slot* sa = Find(ra->GetFormID());
        Slot* sb = sa ? Find(rb->GetFormID()) : nullptr;
        if (!sa || !sb) return false;
        sa->hits.fetch_add(1, std::memory_order_relaxed);
        sb->hits.fetch_add(1, std::memory_order_relaxed);
        return true;
    }

    std::uint64_t Hook_IsCollisionEnabled(RE::hkpCollidableCollidableFilter* a_this, std::uintptr_t a_1, std::uintptr_t a_2, std::uintptr_t a_3) {
        const int abi = g_abi.load(std::memory_order_acquire);
        if (abi == kHiddenReturn && g_count.load(std::memory_order_relaxed) >= 2 && a_1 && a_2 && a_3) {
            if (BothInScene(*reinterpret_cast<const RE::hkpCollidable*>(a_2), *reinterpret_cast<const RE::hkpCollidable*>(a_3))) {
                *reinterpret_cast<bool*>(a_1) = false;
                return a_1;
            }
        } else if (abi == kPlainBool && g_count.load(std::memory_order_relaxed) >= 2 && a_1 && a_2) {
            if (BothInScene(*reinterpret_cast<const RE::hkpCollidable*>(a_1), *reinterpret_cast<const RE::hkpCollidable*>(a_2))) return 0;
        }
        const std::uint64_t r = g_original(a_this, a_1, a_2, a_3);
        if (abi == kUnknown) {
            if (r == a_1) g_abi.store(kHiddenReturn, std::memory_order_release);
            else if (g_probeCalls.fetch_add(1, std::memory_order_relaxed) > 5000) g_abi.store(kPlainBool, std::memory_order_release);
        }
        return r;
    }

    const char* AbiName() {
        switch (g_abi.load()) {
        case kHiddenReturn: return "hkBool through a hidden pointer";
        case kPlainBool:    return "plain bool";
        default:            return "not known yet";
        }
    }
}

void PairCollision::Install() noexcept {
    if (g_installed) return;
    g_installed = true;
    g_on = ReadSwitch();
    SKSE::log::info("[Collide] S496 pair collision filter switch: {} (SNBaka_Debug.ini bPairCollisionFilter)", g_on ? "ON" : "off");
    if (!g_on) return;
    try {
        REL::Relocation<std::uintptr_t> vtbl{ RE::VTABLE_bhkCollisionFilter[1] };
        g_original = vtbl.write_vfunc(0x1, Hook_IsCollisionEnabled);
        SKSE::log::info("[Collide] S496 pair collision filter installed (bhkCollisionFilter IsCollisionEnabled)");
    } catch (...) {
        g_on = false;
        SKSE::log::error("[Collide] S496 pair collision filter NOT installed - hook failed; scenes keep the bumper shrink only");
    }
}

void PairCollision::OnCollisionToggle(RE::Actor* a_actor, bool a_disable) noexcept {
    if (!g_on || !a_actor) return;
    const auto id = a_actor->GetFormID();
    const char* name = a_actor->GetDisplayFullName() ? a_actor->GetDisplayFullName() : "?";
    std::lock_guard lk(g_writeLock);
    Slot* existing = Find(id);
    if (a_disable) {
        if (existing) return;   // repeat disable from an overlapping call site
        if (!g_live.load()) {   // S537
            SKSE::log::info("[Collide] '{}' ({:08X}) not added to the scene set: the filter is paused -- S537 COLLIDE-LIVE", name, id);
            return;
        }
        for (auto& s : g_slots) {
            if (s.id.load(std::memory_order_acquire) == 0) {
                s.hits.store(0, std::memory_order_relaxed);
                s.id.store(id, std::memory_order_release);
                const auto n = g_count.fetch_add(1) + 1;
                SKSE::log::info("[Collide] S496 '{}' ({:08X}) joins the scene set ({} in it): controllers in the set ignore each other (S524 filter call: {})",
                    name, id, n, AbiName());
                return;
            }
        }
        SKSE::log::warn("[Collide] S496 scene set full ({} slots) - '{}' keeps normal collision", kSlots, name);
        return;
    }
    if (!existing) return;
    const auto hits = existing->hits.load(std::memory_order_relaxed);
    existing->id.store(0, std::memory_order_release);
    const auto n = g_count.fetch_sub(1) - 1;
    SKSE::log::info("[Collide] S496 '{}' ({:08X}) leaves the scene set ({} left): {} controller contacts were skipped (S524 body pairs asked about so far: {}, filter call: {})",
        name, id, n, hits, g_ctrlPairs.load(), AbiName());
}

// S537: the kit's A/B round. Paused = nobody new joins the scene set; whoever is in it now leaves at the scene's end.
extern "C" __declspec(dllexport) void SNBaka_SetPairCollision(bool a_on) {
    g_live = a_on;
    SKSE::log::info("[Collide] pair collision filter work: {} (installed {}) -- S537 COLLIDE-LIVE", a_on ? "ON" : "paused (the kit's A/B round)", g_on);
}

void PairCollision::Clear() noexcept {
    if (!g_on) return;
    std::lock_guard lk(g_writeLock);
    for (auto& s : g_slots) {
        s.id.store(0, std::memory_order_release);
        s.hits.store(0, std::memory_order_relaxed);
    }
    g_count.store(0);
    SKSE::log::info("[Collide] S496 scene set cleared (game load)");
}
