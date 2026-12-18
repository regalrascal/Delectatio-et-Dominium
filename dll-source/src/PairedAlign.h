#pragma once

// S507 Paired Align, merged into the Baka DLL from "CS - Paired Align 0.3.1" by Hedgeborn (Shin), who gave the
// source freely. Poses the skeletons of a DeD / Baka paired scene so the actors meet: his kisses, hugs and arm
// hold, his size fix, and (S507) the "contact" kind that puts hands on named body targets (gropes, fondles,
// spanks). Config: Data/SKSE/Plugins/SNBaka_PairedAlign/*.json. Code: src/pairedalign/.
// Off unless SNBaka_Debug.ini has bPairedAlign=1 (spike). Stays off when his CSPairedAlign.dll is loaded.
namespace PairedAlign {
    void Install() noexcept;  // kDataLoaded
    void Clear() noexcept;    // game load / new game
}
