#include "materialsystem2.hpp"

#include <algorithm>

namespace cs2::materialsystem2 {

CMaterial2Instance::CMaterial2Instance(std::string name, std::string shader_name, std::int32_t id) noexcept
    : name_(std::move(name)), shader_name_(std::move(shader_name)), material_id_(id) {}

bool CMaterialSystem2::Init() {
    initialized_ = true;
    return true;
}

void CMaterialSystem2::Shutdown() {
    materials_.clear();
    initialized_ = false;
}

IMaterial2Instance* CMaterialSystem2::FindOrCreateMaterialFromResource(const char* material_resource_name) {
    if (!initialized_ || material_resource_name == nullptr || material_resource_name[0] == '\0') {
        return nullptr;
    }

    const std::string key(material_resource_name);
    const auto it = materials_.find(key);
    if (it != materials_.end()) {
        it->second->IncrementRefCount();
        return it->second.get();
    }

    auto instance = std::make_unique<CMaterial2Instance>(key, "csgo_complex.vfx", next_material_id_++);
    CMaterial2Instance* raw = instance.get();
    materials_.emplace(key, std::move(instance));
    return raw;
}

void CMaterialSystem2::ForceReloadShaders() {
    ++shader_reload_epoch_;
}

void CMaterialSystem2::SetTonemapParameters(const PostProcessingTonemapParameters_t& params) {
    tonemap_ = params;
    tonemap_.min_exposure = std::max(0.01f, tonemap_.min_exposure);
    tonemap_.max_exposure = std::max(tonemap_.min_exposure, tonemap_.max_exposure);
}

PostProcessingTonemapParameters_t CMaterialSystem2::GetTonemapParameters() const {
    return tonemap_;
}

} // namespace cs2::materialsystem2
