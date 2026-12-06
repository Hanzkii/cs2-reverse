#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Visibility Cluster & PVS Builder (visbuilder.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::visbuilder {

struct VoxelClusterBounds {
    float min_xyz[3]{0.0f, 0.0f, 0.0f};
    float max_xyz[3]{0.0f, 0.0f, 0.0f};
    std::uint32_t cluster_id{0};
};

class IVisBuilder {
public:
    virtual ~IVisBuilder() = default;
    virtual bool BuildVisibilityGrid(float voxel_size) noexcept = 0;
    virtual std::uint32_t GetClusterCount() const noexcept = 0;
    virtual bool QueryClusterVisible(std::uint32_t from_cluster, std::uint32_t to_cluster) const noexcept = 0;
};

} // namespace cs2::visbuilder
