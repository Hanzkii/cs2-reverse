#pragma once

// ============================================================================
// Source 2 VPhysics2 / Rubikon SDK Interface (vphysics2.dll)
// Target Binary: vphysics2.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::vphysics2 {

inline constexpr const char* VPHYSICS2_INTERFACE_VERSION = "VPhysics2_Interface_001";
inline constexpr float RUBIKON_SKIN_MARGIN = 0.03125f; // 1/32 inch

struct PhysVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct PhysAABB {
    PhysVec3 mins{};
    PhysVec3 maxs{};
};

struct RayTraceResult {
    bool hit{false};
    float fraction{1.0f};
    PhysVec3 hit_pos{};
    PhysVec3 normal{};
};

class IVPhysics2World;

/// Pure virtual interface for Source 2 `VPhysics2_Interface_001` (`vphysics2.dll`).
class IVPhysics2 {
public:
    virtual ~IVPhysics2() = default;

    /// Initializes Rubikon physics engine (`RnStartup`).
    virtual bool Startup() = 0;

    /// Shuts down Rubikon physics engine (`RnShutdown`).
    virtual void Shutdown() = 0;

    /// Creates a new Rubikon simulation world (`CVPhys2World`).
    virtual IVPhysics2World* CreateWorld() = 0;

    /// Destroys a Rubikon simulation world.
    virtual void DestroyWorld(IVPhysics2World* world) = 0;

    /// Performs an exact AABB slab-clipping raycast with 1/32" Rubikon skin tolerance.
    virtual RayTraceResult TraceRayAABB(
        const PhysVec3& start,
        const PhysVec3& end,
        const PhysAABB& box) const = 0;
};

} // namespace cs2::vphysics2
