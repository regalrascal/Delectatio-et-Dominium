#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <optional>
#include <unordered_map>

namespace SLVR {
// Tokens order asynchronous game-thread work across stage changes, termination,
// scene restarts, and load boundaries. No queued task retains a Thread::Instance.
class RequestTracker {
public:
    using Slot = std::array<float, 7>;
    using Token = std::uint64_t;
    Token Begin(std::uint32_t actor, const Slot& slot) {
        std::lock_guard lock(mutex); const auto token=++serial;
        entries[actor]={token,slot}; return token;
    }
    Token Cancel(std::uint32_t actor) {
        std::lock_guard lock(mutex); const auto token=++serial;
        entries[actor]={token,std::nullopt}; return token;
    }
    std::optional<Token> Update(std::uint32_t actor,const Slot& slot) {
        std::lock_guard lock(mutex); const auto it=entries.find(actor);
        if(it==entries.end() || !it->second.slot) return std::nullopt;
        bool changed=false;
        for(std::size_t i=0;i<slot.size();++i)
            changed |= std::abs((*it->second.slot)[i]-slot[i])>0.0001f;
        if(!changed) return std::nullopt;
        it->second.slot=slot; return it->second.token;
    }
    std::optional<Slot> Snapshot(std::uint32_t actor,Token token) {
        std::lock_guard lock(mutex); const auto it=entries.find(actor);
        return it!=entries.end() && it->second.token==token ? it->second.slot : std::nullopt;
    }
    bool Current(std::uint32_t actor,Token token) {
        std::lock_guard lock(mutex); const auto it=entries.find(actor);
        return it!=entries.end() && it->second.token==token;
    }
    void Reset() { std::lock_guard lock(mutex); entries.clear(); }
private:
    struct Entry { Token token; std::optional<Slot> slot; };
    std::mutex mutex;
    Token serial{}; // Never reset: actor IDs and tasks can survive a load boundary.
    std::unordered_map<std::uint32_t,Entry> entries;
};
}
