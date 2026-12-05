#pragma once

// ============================================================================
// Source 2 VPhysics2 / Rubikon Implementation Header (vphysics2.dll)
// Provenance:
//   CreateInterface:         vphysics2.dll @ 0x180350120
//   RnStartup:               vphysics2.dll @ 0x1801afc50
//   RnShutdown:              vphysics2.dll @ 0x180009030
//   ConvexPolyhedronRaycast: vphysics2.dll @ 0x1802544a0
//   CapsuleRaycastSweep:     vphysics2.dll @ 0x18016caf0
//   GetResourceManifests:    vphysics2.dll @ 0x1803523a0
//   InstallSchemaBindings:   vphysics2.dll @ 0x1803526d0
// ============================================================================

#include "../../sdk/include/vphysics2/ivphysics2.hpp"
#include <memory>
#include <vector>

namespace cs2::vphysics2 {

struct RubikonWorldState {
    std::uint32_t world_id{0};
    float gravity_z{-800.0f};
    std::uint32_t step_count{0};
};

class CVPhysics2Interface final : public IVPhysics2 {
public:
    CVPhysics2Interface() noexcept = default;
    ~CVPhysics2Interface() override = default;

    bool Startup() override;
    void Shutdown() override;
    IVPhysics2World* CreateWorld() override;
    void DestroyWorld(IVPhysics2World* world) override;
    RayTraceResult TraceRayAABB(
        const PhysVec3& start,
        const PhysVec3& end,
        const PhysAABB& box) const override;

    [[nodiscard]] std::uint32_t GetWorldCount() const noexcept {
        return static_cast<std::uint32_t>(worlds_.size());
    }

private:
    bool started_{false};
    std::uint32_t next_world_id_{1};
    std::vector<std::unique_ptr<RubikonWorldState>> worlds_;
};

} // namespace cs2::vphysics2
