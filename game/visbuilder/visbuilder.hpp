#pragma once

#include "../../sdk/include/visbuilder/ivisbuilder.hpp"
#include <vector>

namespace game::visbuilder {

class CVisBuilder final : public cs2::visbuilder::IVisBuilder {
public:
    bool BuildVisibilityGrid(float voxel_size) noexcept override;
    std::uint32_t GetClusterCount() const noexcept override;
    bool QueryClusterVisible(std::uint32_t from_cluster, std::uint32_t to_cluster) const noexcept override;

private:
    float voxel_size_{64.0f};
    std::vector<cs2::visbuilder::VoxelClusterBounds> clusters_;
};

} // namespace game::visbuilder
