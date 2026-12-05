#pragma once

// ============================================================================
// Source 2 Particle System SDK Interface (particles.dll)
// Target Binary: particles.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::particles {

inline constexpr const char* PARTICLESYSTEM_INTERFACE_VERSION = "ParticleSystemMgr003";

struct ParticleVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct ParticleSimStep {
    float dt{0.015625f};
    std::uint32_t active_particles{0};
    std::uint32_t max_particles{1024};
};

class IParticleCollection;

/// Pure virtual interface for Source 2 `ParticleSystemMgr003` (`particles.dll`).
class IParticleSystemMgr {
public:
    virtual ~IParticleSystemMgr() = default;

    /// Initializes particle operator registries, volumetric voxel grids, and simulation pools.
    virtual bool Init() = 0;

    /// Shuts down active particle collections and operator state.
    virtual void Shutdown() = 0;

    /// Creates a new particle collection instance from a `.vpcf_c` resource.
    virtual IParticleCollection* CreateParticleCollection(const char* effect_name, const ParticleVec3& origin) = 0;

    /// Steps active particle emitters, operators, and volumetric smoke/inferno grids.
    virtual void Simulate(float delta_seconds) = 0;

    /// Returns total active particle collections.
    virtual std::uint32_t GetActiveCollectionCount() const = 0;
};

} // namespace cs2::particles
