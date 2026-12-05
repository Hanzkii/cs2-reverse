#pragma once

// ============================================================================
// Source 2 Particle System Implementation Header (particles.dll)
// Provenance:
//   CreateInterface:           particles.dll @ 0x1804252f0
//   BinaryProperties_GetValue: particles.dll @ 0x1800d0360
//   ExtractModuleMetadata:     particles.dll @ 0x1800d07b0
//   GetResourceManifests:      particles.dll @ 0x180429730
//   InstallSchemaBindings:     particles.dll @ 0x180429a60
// ============================================================================

#include "../../sdk/include/particles/iparticles.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::particles {

struct ParticleCollectionRecord {
    std::string effect_name;
    ParticleVec3 origin{};
    ParticleSimStep sim{};
    float age_seconds{0.0f};
};

class CParticleSystemMgr final : public IParticleSystemMgr {
public:
    CParticleSystemMgr() noexcept = default;
    ~CParticleSystemMgr() override = default;

    bool Init() override;
    void Shutdown() override;
    IParticleCollection* CreateParticleCollection(const char* effect_name, const ParticleVec3& origin) override;
    void Simulate(float delta_seconds) override;
    std::uint32_t GetActiveCollectionCount() const override;

private:
    bool initialized_{false};
    std::vector<std::unique_ptr<ParticleCollectionRecord>> collections_;
};

} // namespace cs2::particles
