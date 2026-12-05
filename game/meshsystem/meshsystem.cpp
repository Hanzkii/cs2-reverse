#include "meshsystem.hpp"

#include <algorithm>

namespace cs2::meshsystem {

bool CMeshSystem::Init() {
    initialized_ = true;
    return true;
}

void CMeshSystem::Shutdown() {
    meshes_.clear();
    morph_sets_.clear();
    initialized_ = false;
}

IMeshResource* CMeshSystem::FindOrCreateMesh(const char* mesh_name) {
    if (!initialized_ || mesh_name == nullptr || mesh_name[0] == '\0') {
        return nullptr;
    }

    const std::string key(mesh_name);
    const auto it = meshes_.find(key);
    if (it != meshes_.end()) {
        return reinterpret_cast<IMeshResource*>(it->second.get());
    }

    auto rec = std::make_unique<MeshResourceRecord>();
    rec->name = key;
    rec->vb_desc.lod_level = 0;
    MeshResourceRecord* raw = rec.get();
    meshes_.emplace(key, std::move(rec));
    return reinterpret_cast<IMeshResource*>(raw);
}

void CMeshSystem::EvaluateFlexRules(
    std::uint32_t morph_set_id,
    const float* flex_inputs,
    float* out_weights,
    std::uint32_t count) const {
    if (flex_inputs == nullptr || out_weights == nullptr || count == 0) {
        return;
    }

    const float scale = (morph_sets_.find(morph_set_id) != morph_sets_.end()) ? 1.0f : 0.0f;
    for (std::uint32_t i = 0; i < count; ++i) {
        out_weights[i] = std::clamp(flex_inputs[i] * scale, 0.0f, 1.0f);
    }
}

std::uint32_t CMeshSystem::GetLoadedMeshCount() const {
    return static_cast<std::uint32_t>(meshes_.size());
}

void CMeshSystem::RegisterMorphSet(std::uint32_t morph_set_id, std::int32_t width, std::int32_t height) {
    CMorphSetData data{};
    data.morph_set_id = morph_set_id;
    data.width = width;
    data.height = height;
    morph_sets_[morph_set_id] = data;
}

} // namespace cs2::meshsystem
