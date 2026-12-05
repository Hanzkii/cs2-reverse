#include "particles.hpp"

namespace cs2::particles {

bool CParticleSystemMgr::Init() {
    initialized_ = true;
    return true;
}

void CParticleSystemMgr::Shutdown() {
    collections_.clear();
    initialized_ = false;
}

IParticleCollection* CParticleSystemMgr::CreateParticleCollection(
    const char* effect_name,
    const ParticleVec3& origin) {
    if (!initialized_ || effect_name == nullptr || effect_name[0] == '\0') {
        return nullptr;
    }

    auto rec = std::make_unique<ParticleCollectionRecord>();
    rec->effect_name = effect_name;
    rec->origin = origin;
    ParticleCollectionRecord* raw = rec.get();
    collections_.push_back(std::move(rec));
    return reinterpret_cast<IParticleCollection*>(raw);
}

void CParticleSystemMgr::Simulate(float delta_seconds) {
    if (!initialized_ || delta_seconds <= 0.0f) {
        return;
    }
    for (const auto& col : collections_) {
        col->sim.dt = delta_seconds;
        col->age_seconds += delta_seconds;
    }
}

std::uint32_t CParticleSystemMgr::GetActiveCollectionCount() const {
    return static_cast<std::uint32_t>(collections_.size());
}

} // namespace cs2::particles
