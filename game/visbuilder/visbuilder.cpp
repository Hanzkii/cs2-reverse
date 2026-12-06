#include "visbuilder.hpp"

namespace game::visbuilder {

bool CVisBuilder::BuildVisibilityGrid(float voxel_size) noexcept {
    if (voxel_size <= 0.0f) {
        return false;
    }
    voxel_size_ = voxel_size;
    return true;
}

std::uint32_t CVisBuilder::GetClusterCount() const noexcept {
    return static_cast<std::uint32_t>(clusters_.size());
}

bool CVisBuilder::QueryClusterVisible(std::uint32_t from_cluster, std::uint32_t to_cluster) const noexcept {
    return from_cluster == to_cluster;
}

} // namespace game::visbuilder
