#pragma once

#include <RE/Skyrim.h>
#include "RequestTracker.h"

#include <array>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace SLVR
{
    // How a single AnimObject should be anchored.
    //
    // kBone is the engine-native behaviour: FNIS AnimObjects are authored
    // relative to a skeleton node (usually AnimObjectA/B/L/R or a hand bone)
    // and the animation itself drives that node.  Nothing has to be computed
    // by hand -- the animation data already places the prop correctly.
    //
    // kWorld is the rare exception: the model is authored in scene space and
    // must not inherit the player's VRIK/HMD-driven skeleton root, so it gets
    // reparented to the cell scene graph with an explicit world transform.
    enum class AttachMode
    {
        kBone,
        kWorld
    };

    class AnimObjectManager final
    {
    public:
        static AnimObjectManager& GetSingleton();

        void LoadOverrides();
        void BuildEventMap();
        bool QueueApplyAt(RE::Actor* a_actor, std::string a_eventName, std::array<float, 7> a_slotTransform);
        void QueueClear(RE::Actor* a_actor);
        void QueueUpdatePlacement(RE::Actor* a_actor, std::array<float, 7> a_slotTransform);
        void ClearAll();
        std::uint32_t GetMappedEventCount() const;

    private:
        struct Attachment
        {
            RE::NiPointer<RE::NiNode>     parent;
            RE::NiPointer<RE::NiAVObject> object;
            std::optional<RE::NiTransform> worldNifLocal;
        };

        struct Resolved
        {
            RE::NiNode* target{ nullptr };
            AttachMode  mode{ AttachMode::kBone };
            std::string nodeName;
            std::string locator;
            bool        overridden{ false };
        };

        using EventMap   = std::unordered_map<std::string, std::vector<std::string>>;
        using SourceMap  = std::unordered_map<std::string, std::string>;
        using ModeMap    = std::unordered_map<std::string, AttachMode>;

        static std::string Normalize(std::string a_value);
        static bool        IsCanonicalFNISList(const std::filesystem::path& a_path);
        static void        ParseFNISList(const std::filesystem::path& a_path, EventMap& a_map, SourceMap& a_source);
        static void        RefreshSubtree(RE::NiAVObject* a_object, RE::NiNode* a_parent);

        void ApplyNow(RE::Actor* a_actor, const std::string& a_eventName, const std::array<float, 7>* a_slotTransform = nullptr);
        void ClearNow(RE::Actor* a_actor);
        void UpdatePlacementNow(RE::Actor* a_actor, const std::array<float, 7>& a_slotTransform);
        bool AttachForm(RE::Actor* a_actor, const std::string& a_editorID, const std::array<float, 7>* a_slotTransform);

        Resolved ResolveTarget(RE::Actor* a_actor, RE::NiNode* a_model, const std::string& a_editorID) const;

        RequestTracker _requests;
        mutable std::mutex _mapLock;
        EventMap           _eventMap;
        ModeMap            _overrides;

        std::unordered_map<RE::FormID, std::vector<Attachment>> _attachments;
    };
}
