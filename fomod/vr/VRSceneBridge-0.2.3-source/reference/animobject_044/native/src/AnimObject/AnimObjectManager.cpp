#include "AnimObjectManager.h"

#include <SKSE/SKSE.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <numbers>
#include <sstream>
#include <unordered_set>

namespace
{
    std::string Trim(std::string a_value)
    {
        const auto first = a_value.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            return {};
        }
        const auto last = a_value.find_last_not_of(" \t\r\n");
        return a_value.substr(first, last - first + 1);
    }

    bool EndsWithHKX(const std::string& a_value)
    {
        auto lowered = a_value;
        std::ranges::transform(lowered, lowered.begin(), [](unsigned char a_ch) {
            return static_cast<char>(std::tolower(a_ch));
        });
        return lowered.ends_with(".hkx");
    }

    constexpr float kDegreesToRadians = std::numbers::pi_v<float> / 180.0F;
}

namespace SLVR
{
    AnimObjectManager& AnimObjectManager::GetSingleton()
    {
        static AnimObjectManager singleton;
        return singleton;
    }

    std::string AnimObjectManager::Normalize(std::string a_value)
    {
        a_value = Trim(std::move(a_value));
        std::ranges::transform(a_value, a_value.begin(), [](unsigned char a_ch) {
            return static_cast<char>(std::tolower(a_ch));
        });
        return a_value;
    }

    // -----------------------------------------------------------------------
    // Optional user overrides
    // -----------------------------------------------------------------------
    // Static analysis cannot possibly know the intent of every ANIO shipped by
    // every animation pack.  If a single prop still ends up in the wrong space,
    // the user can force its classification here without a recompile.
    //
    //   Data\SKSE\Plugins\SLPVRAnimObject.ini
    //   [Overrides]
    //   AOXCrossFrame = world
    //   SomeHandProp  = bone
    void AnimObjectManager::LoadOverrides()
    {
        ModeMap overrides;

        const auto path = std::filesystem::current_path() / "Data" / "SKSE" / "Plugins" / "SLPVRAnimObject.ini";
        std::error_code error;
        if (!std::filesystem::exists(path, error)) {
            spdlog::info("[SLP_VR_ANIMOBJECT] No override file at {} (normal - built-in classification is used)", path.string());
            return;
        }

        std::ifstream input(path);
        if (!input.is_open()) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] Could not open override file: {}", path.string());
            return;
        }

        std::string line;
        while (std::getline(input, line)) {
            line = Trim(std::move(line));
            if (line.empty() || line.front() == ';' || line.front() == '#' || line.front() == '[') {
                continue;
            }

            const auto separator = line.find('=');
            if (separator == std::string::npos) {
                continue;
            }

            const auto key = Normalize(line.substr(0, separator));
            const auto value = Normalize(line.substr(separator + 1));
            if (key.empty()) {
                continue;
            }

            if (value == "world" || value == "ground" || value == "fixed" || value == "scene") {
                overrides[key] = AttachMode::kWorld;
            } else if (value == "bone" || value == "skeleton" || value == "actor" || value == "follow") {
                overrides[key] = AttachMode::kBone;
            } else {
                spdlog::warn("[SLP_VR_ANIMOBJECT] Override '{}' has unknown value '{}' (expected 'bone' or 'world')", key, value);
                continue;
            }
            spdlog::info("[SLP_VR_ANIMOBJECT] Override: {} -> {}", key, value);
        }

        _overrides = std::move(overrides);
        spdlog::info("[SLP_VR_ANIMOBJECT] Loaded {} AnimObject override(s)", _overrides.size());
    }

    bool AnimObjectManager::IsCanonicalFNISList(const std::filesystem::path& a_path)
    {
        if (!a_path.has_filename() || Normalize(a_path.extension().string()) != ".txt") {
            return false;
        }

        const auto name = Normalize(a_path.filename().string());
        return name.starts_with("fnis_") && name.ends_with("_list.txt");
    }

    void AnimObjectManager::ParseFNISList(const std::filesystem::path& a_path, EventMap& a_map, SourceMap& a_source)
    {
        std::ifstream input(a_path);
        if (!input.is_open()) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] Could not open FNIS list: {}", a_path.string());
            return;
        }

        const auto fileName = a_path.filename().string();

        std::string line;
        while (std::getline(input, line)) {
            line = Trim(std::move(line));
            if (line.empty() || line.front() == '\'') {
                continue;
            }

            std::istringstream stream(line);
            std::vector<std::string> tokens;
            for (std::string token; stream >> token;) {
                if (!token.empty() && token.front() == '\'') {
                    break;
                }
                tokens.push_back(std::move(token));
            }

            const auto hkxIt = std::ranges::find_if(tokens, EndsWithHKX);
            if (hkxIt == tokens.end() || hkxIt == tokens.begin() || std::next(hkxIt) == tokens.end()) {
                continue;
            }

            const auto eventName = Normalize(*std::prev(hkxIt));

            // Two different packs defining the same animation event is a real
            // source of "furniture belonging to another actor shows up on me":
            // both ANIO sets get merged onto whoever fires the event.  Surface
            // it instead of silently accumulating.
            if (const auto sourceIt = a_source.find(eventName); sourceIt == a_source.end()) {
                a_source.emplace(eventName, fileName);
            } else if (sourceIt->second != fileName) {
                spdlog::warn(
                    "[SLP_VR_ANIMOBJECT] Animation event '{}' is declared in both '{}' and '{}'; AnimObjects from both lists will be attached together",
                    eventName, sourceIt->second, fileName);
            }

            auto& objects = a_map[eventName];
            for (auto it = std::next(hkxIt); it != tokens.end(); ++it) {
                auto editorID = Trim(*it);
                if (const auto slash = editorID.find('/'); slash != std::string::npos) {
                    editorID.resize(slash);
                }
                if (editorID.empty()) {
                    continue;
                }
                if (std::ranges::find(objects, editorID) == objects.end()) {
                    objects.push_back(std::move(editorID));
                }
            }
        }
    }

    void AnimObjectManager::BuildEventMap()
    {
        LoadOverrides();

        EventMap  newMap;
        SourceMap sources;
        std::uint32_t listCount = 0;

        std::error_code error;
        const auto root = std::filesystem::current_path() / "Data" / "meshes" / "actors" / "character" / "animations";
        if (!std::filesystem::exists(root, error)) {
            spdlog::error("[SLP_VR_ANIMOBJECT] Animation directory not found: {}", root.string());
            return;
        }

        const auto options = std::filesystem::directory_options::skip_permission_denied;
        for (std::filesystem::recursive_directory_iterator it(root, options, error), end; it != end; it.increment(error)) {
            if (error) {
                spdlog::warn("[SLP_VR_ANIMOBJECT] FNIS scan error: {}", error.message());
                error.clear();
                continue;
            }
            if (it->is_regular_file(error) && IsCanonicalFNISList(it->path())) {
                ParseFNISList(it->path(), newMap, sources);
                ++listCount;
            }
        }

        std::uint32_t objectCount = 0;
        for (const auto& [eventName, objects] : newMap) {
            objectCount += static_cast<std::uint32_t>(objects.size());
        }

        {
            std::scoped_lock lock(_mapLock);
            _eventMap = std::move(newMap);
        }
        spdlog::info("[SLP_VR_ANIMOBJECT] Indexed {} FNIS lists, {} animation events, {} AnimObject references", listCount, GetMappedEventCount(), objectCount);
    }

    bool AnimObjectManager::QueueApplyAt(RE::Actor* a_actor, std::string a_eventName, std::array<float, 7> slot)
    {
        if (!REL::Module::IsVR() || !a_actor || !a_actor->IsPlayerRef() || a_eventName.empty()) return false;
        for (float v : slot) if (!std::isfinite(v)) return false;
        if (slot[6] <= 0) return false;
        const auto normalized = Normalize(std::move(a_eventName));
        bool mapped;
        { std::scoped_lock lock(_mapLock); mapped = _eventMap.contains(normalized); }
        const auto id = a_actor->GetFormID();
        const auto token = _requests.Begin(id, slot);
        const auto handle = a_actor->GetHandle();
        SKSE::GetTaskInterface()->AddTask([handle, normalized, id, token]() {
            auto& self = GetSingleton();
            const auto latest = self._requests.Snapshot(id, token);
            const auto actorPtr = handle.get();
            auto* actor = actorPtr ? actorPtr->As<RE::Actor>() : nullptr;
            if (latest && actor && actor->Is3DLoaded()) self.ApplyNow(actor, normalized, &*latest);
        });
        spdlog::info("[SLP_VR_ANIMOBJECT] queued event={} mapped={} slot={},{},{} yaw_deg={} scale={}",
            normalized, mapped, slot[0], slot[1], slot[2], slot[5], slot[6]);
        return mapped;
    }

    void AnimObjectManager::QueueClear(RE::Actor* actor)
    {
        if (!REL::Module::IsVR() || !actor || !actor->IsPlayerRef()) return;
        const auto id=actor->GetFormID(); const auto token=_requests.Cancel(id);
        const auto handle=actor->GetHandle();
        SKSE::GetTaskInterface()->AddTask([handle,id,token]() {
            auto& self=GetSingleton(); const auto ptr=handle.get();
            if (self._requests.Current(id,token) && ptr) self.ClearNow(ptr->As<RE::Actor>());
        });
    }

    void AnimObjectManager::QueueUpdatePlacement(RE::Actor* actor, std::array<float,7> slot)
    {
        if (!REL::Module::IsVR() || !actor || !actor->IsPlayerRef()) return;
        for(float v:slot) if(!std::isfinite(v)) return;
        if(slot[6]<=0) return;
        const auto id=actor->GetFormID(); const auto token=_requests.Update(id,slot);
        if(!token) return;
        const auto handle=actor->GetHandle();
        SKSE::GetTaskInterface()->AddTask([handle,id,token=*token]() {
            auto& self=GetSingleton(); const auto latest=self._requests.Snapshot(id,token);
            const auto ptr=handle.get();
            if(latest && ptr) self.UpdatePlacementNow(ptr->As<RE::Actor>(),*latest);
        });
    }

    void AnimObjectManager::ClearAll()
    {
        // Called on SKSE load/new-game boundaries, before replacing the old scene graph.
        _requests.Reset();
        for(auto& [id, objects]:_attachments) {
            for(auto& item:objects)
                if(item.parent && item.object && item.object->parent==item.parent.get())
                    item.parent->DetachChild(item.object.get());
        }
        _attachments.clear();
        spdlog::info("[SLP_VR_ANIMOBJECT] cleared at load boundary; pending requests invalidated");
    }

    void AnimObjectManager::UpdatePlacementNow(RE::Actor* actor,const std::array<float,7>& slot)
    {
        if(!actor) return;
        const auto it=_attachments.find(actor->GetFormID());
        if(it==_attachments.end()) return;
        RE::NiTransform target;
        target.translate={slot[0],slot[1],slot[2]};
        target.rotate.SetEulerAnglesXYZ(0,0,slot[5]*kDegreesToRadians);
        target.scale=slot[6];
        for(auto& item:it->second) {
            if(!item.worldNifLocal || !item.parent || !item.object || item.object->parent!=item.parent.get()) continue;
            item.object->local=item.parent->world.Invert() * (target * *item.worldNifLocal);
            RefreshSubtree(item.object.get(),item.parent.get());
        }
    }

    std::uint32_t AnimObjectManager::GetMappedEventCount() const
    {
        std::scoped_lock lock(_mapLock);
        return static_cast<std::uint32_t>(_eventMap.size());
    }

    void AnimObjectManager::ApplyNow(RE::Actor* a_actor, const std::string& a_eventName, const std::array<float, 7>* a_slotTransform)
    {
        ClearNow(a_actor);

        std::vector<std::string> editorIDs;
        {
            std::scoped_lock lock(_mapLock);
            if (const auto it = _eventMap.find(a_eventName); it != _eventMap.end()) {
                editorIDs = it->second;
            }
        }

        if (editorIDs.empty()) {
            spdlog::debug("[SLP_VR_ANIMOBJECT] No native AnimObjects mapped for event {}", a_eventName);
            return;
        }

        std::uint32_t attached = 0;
        for (const auto& editorID : editorIDs) {
            attached += AttachForm(a_actor, editorID, a_slotTransform) ? 1u : 0u;
        }
        spdlog::info("[SLP_VR_ANIMOBJECT] Event {}: attached {}/{} AnimObjects", a_eventName, attached, editorIDs.size());
    }

    void AnimObjectManager::ClearNow(RE::Actor* a_actor)
    {
        if (!a_actor) return;
        const auto it = _attachments.find(a_actor->GetFormID());
        if (it == _attachments.end()) {
            return;
        }

        for (auto& attachment : it->second) {
            if (attachment.parent && attachment.object && attachment.object->parent == attachment.parent.get()) {
                attachment.parent->DetachChild(attachment.object.get());
            }
        }
        spdlog::info("[SLP_VR_ANIMOBJECT] cleared actor={:X} count={}", a_actor->GetFormID(), it->second.size());
        _attachments.erase(it);
    }

    void AnimObjectManager::RefreshSubtree(RE::NiAVObject* a_object, RE::NiNode* a_parent)
    {
        if (!a_object) {
            return;
        }
        // A freshly cloned/reparented node is not always picked up by the
        // selective scene update Skyrim VR performs, so it can stay culled or
        // keep a stale world bound even though AttachChild succeeded.
        a_object->CullNode(false);
        RE::NiUpdateData updateData{ 0.0F, RE::NiUpdateData::Flag::kDirty };
        a_object->Update(updateData);
        if (a_parent) {
            a_parent->UpdateWorldBound();
        }
    }

    bool AnimObjectManager::AttachForm(RE::Actor* a_actor, const std::string& a_editorID, const std::array<float, 7>* a_slotTransform)
    {
        auto* form = RE::TESForm::LookupByEditorID<RE::TESObjectANIO>(a_editorID);
        if (!form) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] ANIO EditorID not found: {}", a_editorID);
            return false;
        }

        const char* modelPath = form->GetModel();
        if (!modelPath || modelPath[0] == '\0') {
            spdlog::warn("[SLP_VR_ANIMOBJECT] ANIO {} has no model path", a_editorID);
            return false;
        }

        RE::NiPointer<RE::NiNode> loadedModel;
        const RE::BSModelDB::DBTraits::ArgsType args{};
        const auto error = RE::BSModelDB::Demand(modelPath, loadedModel, args);
        if (error != RE::BSResource::ErrorCode::kNone || !loadedModel) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] Could not load model {} for {} (error {})", modelPath, a_editorID, static_cast<std::uint32_t>(error));
            return false;
        }

        RE::NiPointer<RE::NiObject> clonedObject{ loadedModel->Clone() };
        RE::NiPointer<RE::NiAVObject> modelClone{ netimmerse_cast<RE::NiAVObject*>(clonedObject.get()) };
        auto* modelNode = modelClone ? modelClone->AsNode() : nullptr;
        if (!modelNode) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] Model root is not a NiNode: {}", modelPath);
            return false;
        }

        const auto resolved = ResolveTarget(a_actor, modelNode, a_editorID);
        if (!resolved.target) {
            spdlog::warn("[SLP_VR_ANIMOBJECT] No suitable third-person attach node for {}", a_editorID);
            return false;
        }

        RE::NiNode* parent = resolved.target;
        std::optional<RE::NiTransform> worldNifLocal;

        if (resolved.mode == AttachMode::kBone) {
            // -------------------------------------------------------------
            // Engine-native path.
            //
            // The animation drives this node and the NIF's own local transform
            // is authored against it.  Any "correction" applied here is what
            // makes props drift, tilt or end up on the wrong actor, so the
            // transform is deliberately left untouched.
            // -------------------------------------------------------------
            parent->AttachChild(modelNode, true);
            RefreshSubtree(modelNode, parent);

            spdlog::info(
                "[SLP_VR_ANIMOBJECT] Bone-attached {} ({}) via {}='{}' -> node '{}' world=({:.1f},{:.1f},{:.1f})",
                a_editorID, modelPath, resolved.locator, resolved.nodeName, parent->name.c_str(),
                modelNode->world.translate.x, modelNode->world.translate.y, modelNode->world.translate.z);
        } else {
            // -------------------------------------------------------------
            // World-fixed path (explicit Frn="Scene Root", or ini override).
            //
            // These models are authored in scene space.  Leaving them under
            // the player's 3D root makes them inherit every VRIK/HMD-driven
            // rotation, which is the "furniture floats with the camera" bug,
            // so they are reparented to the cell scene graph.
            // -------------------------------------------------------------
            auto* actor3D = a_actor->Get3D(false);
            if (!actor3D) {
                actor3D = a_actor->Get3D();
            }
            auto* worldParent = actor3D && actor3D->parent ? actor3D->parent->AsNode() : nullptr;

            if (!worldParent) {
                // Rather than inventing a transform, fall back to the
                // engine-native behaviour.  A prop that follows the body is
                // far less broken than one placed at a guessed position.
                spdlog::warn("[SLP_VR_ANIMOBJECT] World parent unavailable for {}; falling back to bone attachment", a_editorID);
                parent->AttachChild(modelNode, true);
                RefreshSubtree(modelNode, parent);
            } else {
                const auto nifLocal = modelNode->local;
                worldNifLocal = nifLocal;

                RE::NiTransform slotWorld;
                const char* source = "ActorRef";
                if (a_slotTransform) {
                    // SexLab Loc: Center combined with this actor's per-slot
                    // offsets, i.e. exactly where SexLab believes this actor
                    // stands.  Authoritative, and unlike ActorRef it is not
                    // dragged around by room-scale movement.
                    source = "SexLabLoc";
                    slotWorld.translate = { (*a_slotTransform)[0], (*a_slotTransform)[1], (*a_slotTransform)[2] };
                    // In VR the slot rotation carries HMD pitch/roll.  Ground
                    // furniture must stay upright, so only the heading is kept.
                    // Intentional model tilt still lives in the NIF local below.
                    slotWorld.rotate.SetEulerAnglesXYZ(0.0F, 0.0F, (*a_slotTransform)[5] * kDegreesToRadians);
                    slotWorld.scale = (*a_slotTransform)[6] > 0.0F ? (*a_slotTransform)[6] : 1.0F;

                    spdlog::debug(
                        "[SLP_VR_ANIMOBJECT] Slot input for {}: pos=({:.1f},{:.1f},{:.1f}) rot=({:.2f},{:.2f},{:.2f}) discardedPitchRoll=({:.2f},{:.2f}) scale={:.4f} actorScale={:.4f}",
                        a_editorID,
                        (*a_slotTransform)[0], (*a_slotTransform)[1], (*a_slotTransform)[2],
                        (*a_slotTransform)[3], (*a_slotTransform)[4], (*a_slotTransform)[5],
                        (*a_slotTransform)[3], (*a_slotTransform)[4],
                        (*a_slotTransform)[6], a_actor->GetScale());
                } else {
                    const auto angle = a_actor->GetAngle();
                    slotWorld.translate = a_actor->GetPosition();
                    slotWorld.rotate.SetEulerAnglesXYZ(0.0F, 0.0F, angle.z);
                    slotWorld.scale = a_actor->GetScale();
                }

                const auto objectWorld = slotWorld * nifLocal;
                modelNode->local = worldParent->world.Invert() * objectWorld;
                parent = worldParent;
                parent->AttachChild(modelNode, true);
                RefreshSubtree(modelNode, parent);

                spdlog::info(
                    "[SLP_VR_ANIMOBJECT] World-fixed {} ({}) via {}='{}' source={} parent='{}' world=({:.1f},{:.1f},{:.1f}) scale={:.4f} culled={}",
                    a_editorID, modelPath, resolved.locator, resolved.nodeName, source, parent->name.c_str(),
                    modelNode->world.translate.x, modelNode->world.translate.y, modelNode->world.translate.z,
                    modelNode->world.scale, modelNode->GetAppCulled());
            }
        }

        Attachment attachment;
        attachment.parent = RE::NiPointer<RE::NiNode>(parent);
        attachment.object = modelClone;
        attachment.worldNifLocal = worldNifLocal;
        _attachments[a_actor->GetFormID()].push_back(std::move(attachment));
        return true;
    }

    AnimObjectManager::Resolved AnimObjectManager::ResolveTarget(RE::Actor* a_actor, RE::NiNode* a_model, const std::string& a_editorID) const
    {
        Resolved out;

        auto* actor3D = a_actor->Get3D(false);
        if (!actor3D) {
            actor3D = a_actor->Get3D();
        }
        if (!actor3D) {
            return out;
        }

        const RE::NiStringExtraData* prn = nullptr;
        const RE::NiStringExtraData* frn = nullptr;
        for (std::uint16_t index = 0; index < a_model->GetExtraDataSize(); ++index) {
            auto* extra = a_model->GetExtraDataAt(index);
            auto* stringExtra = netimmerse_cast<RE::NiStringExtraData*>(extra);
            if (!stringExtra || !stringExtra->value || stringExtra->value[0] == '\0') {
                continue;
            }

            const auto key = Normalize(stringExtra->GetName().c_str());
            if (key == "prn" && !prn) {
                prn = stringExtra;
            } else if (key == "frn" && !frn) {
                frn = stringExtra;
            }
        }

        out.nodeName = "NPC Root [Root]";
        out.locator = "default";
        if (prn) {
            out.nodeName = prn->value;
            out.locator = "Prn";
        } else if (frn) {
            out.nodeName = frn->value;
            out.locator = "Frn";
        }

        // ------------------------------------------------------------------
        // Classification.
        //
        // ONLY an explicit Frn="Scene Root" means "authored in scene space".
        // Everything else -- including Prn=AnimObjectA/AnimObjectB and the
        // no-extra-data default of NPC Root [Root] -- is a normal, animation
        // driven attachment and must keep the engine-native behaviour.
        //
        // Treating AnimObjectA/B or the default as world-fixed throws away the
        // animation that drives those nodes, which is precisely what caused
        // benches, beds and cross frames to sit at wrong offsets.
        // ------------------------------------------------------------------
        const auto normalizedNode = Normalize(out.nodeName);
        out.mode = (out.locator == "Frn" && normalizedNode == "scene root")
                       ? AttachMode::kWorld
                       : AttachMode::kBone;

        if (const auto it = _overrides.find(Normalize(a_editorID)); it != _overrides.end()) {
            out.mode = it->second;
            out.overridden = true;
            spdlog::debug("[SLP_VR_ANIMOBJECT] Override applied to {}: forced {}", a_editorID, out.mode == AttachMode::kWorld ? "world" : "bone");
        }

        if (out.mode == AttachMode::kWorld) {
            // Placeholder; AttachForm reparents to the cell scene graph.
            out.target = actor3D->AsNode();
            if (!out.target) {
                spdlog::warn("[SLP_VR_ANIMOBJECT] AnimObject '{}' uses {}='{}', but actor 3D root is not a NiNode",
                             a_model->name.c_str(), out.locator, out.nodeName);
            }
            return out;
        }

        if (auto* object = actor3D->GetObjectByName(RE::BSFixedString(out.nodeName)); object) {
            if (auto* node = object->AsNode()) {
                out.target = node;
                return out;
            }
        }

        spdlog::warn("[SLP_VR_ANIMOBJECT] Attach node '{}' ({}) not found for {}; falling back to NPC Root [Root]",
                     out.nodeName, out.locator, a_editorID);
        if (auto* object = actor3D->GetObjectByName(RE::BSFixedString("NPC Root [Root]")); object) {
            if (auto* node = object->AsNode()) {
                out.target = node;
                return out;
            }
        }
        out.target = actor3D->AsNode();
        return out;
    }
}
