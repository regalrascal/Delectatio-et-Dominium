#pragma once

// S449 Pair alignment Phase 0: a read-only alignment log for paired scenes.
// Nothing here changes an actor; it only measures and writes "[Align]" lines to the Baka log,
// so user misalignment reports can be sorted by cause (collision push, heels, hidden scale,
// ground height, drift) before any fix is chosen.
namespace AlignmentProbe {
    // Called from SNBakaUI.SetNoCollision (every paired scene disables collision for both actors
    // at its start and restores it at its end). Two disables within a short window form a pair.
    void OnCollisionToggle(RE::Actor* a_actor, bool a_disable) noexcept;
    // S472: true only when SNBaka_Debug.ini has bAlignmentLog=1 (test dists ship it, releases do not).
    bool Enabled() noexcept;
    // S512 DEFEAT-ALIGN-1: every animation event (from the Paired Align NotifyAnimationGraph hook, so it needs
    // bPairedAlign=1 too); acts only on the struggle / chokedown clips. a_accepted = the graph's return value.
    void OnAnimEvent(RE::Actor* a_actor, const char* a_event, bool a_accepted) noexcept;
}
