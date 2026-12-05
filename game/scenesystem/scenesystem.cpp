#include "scenesystem.hpp"

#include <algorithm>

namespace cs2::scenesystem {

bool CSceneSystem::Init() {
    initialized_ = true;
    return true;
}

void CSceneSystem::Shutdown() {
    worlds_.clear();
    initialized_ = false;
}

ISceneWorld* CSceneSystem::CreateSceneWorld(const char* name) {
    if (!initialized_ || name == nullptr || name[0] == '\0') {
        return nullptr;
    }
    auto rec = std::make_unique<SceneWorldRecord>();
    rec->name = name;
    SceneWorldRecord* raw = rec.get();
    worlds_.push_back(std::move(rec));
    return reinterpret_cast<ISceneWorld*>(raw);
}

void CSceneSystem::DestroySceneWorld(ISceneWorld* world) {
    worlds_.erase(
        std::remove_if(worlds_.begin(), worlds_.end(),
            [world](const std::unique_ptr<SceneWorldRecord>& w) {
                return reinterpret_cast<ISceneWorld*>(w.get()) == world;
            }),
        worlds_.end());
}

void CSceneSystem::RenderView(ISceneWorld* world, const SceneViewDesc& view) {
    if (!initialized_ || world == nullptr) {
        return;
    }
    auto* rec = reinterpret_cast<SceneWorldRecord*>(world);
    rec->last_view = view;
    ++rec->rendered_views;
}

} // namespace cs2::scenesystem
