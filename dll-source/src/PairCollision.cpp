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
    bool                       g_installed = false;

    using IsEnabled_t = bool (*)(RE::hkpCollidableCollidableFilter*, const RE::hkpCollidable&, const RE::hkpCollidable&);
    REL::Relocation<IsEnabled_t> g_original;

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

    bool Hook_IsCollisionEnabled(RE::hkpCollidableCollidableFilter* a_this,
                                 const RE::hkpCollidable& a_a, const RE::hkpCollidable& a_b) {
        if (g_count.load(std::memory_order_relaxed) >= 2 && IsCharController(a_a) && IsCharController(a_b)) {
            auto* ra = RE::TESHavokUtilities::FindCollidableRef(a_a);
            auto* rb = RE::TESHavokUtilities::FindCollidableRef(a_b);
            if (ra && rb && ra != rb) {
                Slot* sa = Find(ra->GetFormID());
                Slot* sb = sa ? Find(rb->GetFormID()) : nullptr;
                if (sa && sb) {
                    sa->hits.fetch_add(1, std::memory_order_relaxed);
                    sb->hits.fetch_add(1, std::memory_order_relaxed);
                    return false;
                }
            }
        }
        return g_original(a_this, a_a, a_b);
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
        for (auto& s : g_slots) {
            if (s.id.load(std::memory_order_acquire) == 0) {
                s.hits.store(0, std::memory_order_relaxed);
                s.id.store(id, std::memory_order_release);
                const auto n = g_count.fetch_add(1) + 1;
                SKSE::log::info("[Collide] S496 '{}' ({:08X}) joins the scene set ({} in it): controllers in the set ignore each other",
                    name, id, n);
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
    SKSE::log::info("[Collide] S496 '{}' ({:08X}) leaves the scene set ({} left): {} controller contacts were skipped",
        name, id, n, hits);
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
