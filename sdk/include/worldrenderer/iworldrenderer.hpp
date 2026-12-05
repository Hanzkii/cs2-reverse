#pragma once

// ============================================================================
// Source 2 World Renderer SDK Interface (worldrenderer.dll)
// Target Binary: worldrenderer.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::worldrenderer {

inline constexpr const char* WORLDRENDERER_INTERFACE_VERSION = "WorldRendererBuilder001";

struct WorldVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct WorldNodeBounds {
    WorldVec3 mins{};
    WorldVec3 maxs{};
};

struct WorldDrawBatch {
    std::uint32_t node_index{0};
    std::uint32_t material_index{0};
    std::uint32_t first_index{0};
    std::uint32_t index_count{0};
};

class IWorldInstance;

/// Pure virtual interface for Source 2 `WorldRendererBuilder001` (`worldrenderer.dll`).
class IWorldRendererMgr {
public:
    virtual ~IWorldRendererMgr() = default;

    /// Initializes world geometry clustering and PVS/occlusion culling state.
    virtual bool Init() = 0;

    /// Shuts down loaded world instances and static mesh batches.
    virtual void Shutdown() = 0;

    /// Loads a compiled `.vwrld_c` world resource.
    virtual IWorldInstance* LoadWorld(const char* world_name) = 0;

    /// Computes visible static world batches from a camera origin and frustum radius.
    virtual std::uint32_t CollectVisibleBatches(
        IWorldInstance* world,
        const WorldVec3& camera_pos,
        float max_view_dist,
        WorldDrawBatch* out_batches,
        std::uint32_t max_batches) const = 0;
};

} // namespace cs2::worldrenderer
