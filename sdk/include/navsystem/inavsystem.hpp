#pragma once

// ============================================================================
// Source 2 Navigation System SDK Interface (navsystem.dll)
// Target Binary: navsystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::navsystem {

inline constexpr const char* NAVSYSTEM_INTERFACE_VERSION = "NavSystem_001";
inline constexpr std::uint32_t NAV_MESH_MAGIC = 0xFEEDFACEu;
inline constexpr std::uint32_t NAV_MESH_VERSION = 36u;

struct NavVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct NavBounds {
    NavVec3 mins{};
    NavVec3 maxs{};
};

struct NavQueryFilter {
    std::uint32_t include_flags{0xFFFFFFFFu};
    std::uint32_t exclude_flags{0u};
    float agent_radius{16.0f};
    float agent_height{72.0f};
    float max_climb_height{18.0f};
    float vertical_cost_multiplier{3.0f};
};

class INavArea;
class INavMesh;

/// Pure virtual interface for Source 2 navsystem.dll (`NavSystem_001`).
class INavSystem {
public:
    virtual ~INavSystem() = default;

    /// Initializes navigation mesh subsystem and ConVar bindings.
    virtual bool Init() = 0;

    /// Shuts down navigation mesh storage and frees all loaded meshes.
    virtual void Shutdown() = 0;

    /// Loads a compiled `.nav` resource or map navigation mesh into memory.
    virtual INavMesh* LoadNavMesh(const char* map_name) = 0;

    /// Unloads the active navigation mesh.
    virtual void UnloadNavMesh(INavMesh* mesh) = 0;

    /// Returns the currently active world navigation mesh.
    virtual INavMesh* GetActiveNavMesh() const = 0;

    /// Finds the nearest CNavArea containing or closest to a 3D world position.
    virtual INavArea* GetNearestNavArea(const NavVec3& pos, float max_dist) const = 0;

    /// Executes an A* area search from start_pos to goal_pos (`NavAreaBuildPath`).
    virtual bool BuildPath(
        const NavVec3& start_pos,
        const NavVec3& goal_pos,
        const NavQueryFilter& filter,
        std::uint32_t* out_area_ids,
        std::uint32_t max_areas,
        std::uint32_t* out_area_count) const = 0;
};

} // namespace cs2::navsystem
