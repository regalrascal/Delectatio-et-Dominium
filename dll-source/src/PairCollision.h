#pragma once

// S496 Pair alignment Phase 1 (spike): a per-pair collision filter.
// While two or more actors have their collision turned off by SNBaka.SetNoCollision (a paired scene), their
// character controllers ignore EACH OTHER - and nothing else. Done in the game's collision filter, so no
// actor state is changed and nothing needs restoring. Off unless SNBaka_Debug.ini has bPairCollisionFilter=1.
namespace PairCollision {
    void Install() noexcept;                                      // kDataLoaded: hook the filter (if switched on)
    void OnCollisionToggle(RE::Actor* a_actor, bool a_disable) noexcept;
    void Clear() noexcept;                                        // game load / new game
}
