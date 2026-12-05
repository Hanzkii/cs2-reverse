#include "worldrenderer.hpp"

#include <algorithm>

namespace cs2::worldrenderer {

namespace {

[[nodiscard]] float PointToAABBMinDistSq(const WorldVec3& p, const WorldNodeBounds& b) noexcept {
    const float dx = std::max({b.mins.x - p.x, 0.0f, p.x - b.maxs.x});
    const float dy = std::max({b.mins.y - p.y, 0.0f, p.y - b.maxs.y});
    const float dz = std::max({b.mins.z - p.z, 0.0f, p.z - b.maxs.z});
    return dx * dx + dy * dy + dz * dz;
}

} // namespace

bool CWorldRendererMgr::Init() {
    initialized_ = true;
    return true;
}

void CWorldRendererMgr::Shutdown() {
    worlds_.clear();
    initialized_ = false;
}

IWorldInstance* CWorldRendererMgr::LoadWorld(const char* world_name) {
    if (!initialized_ || world_name == nullptr || world_name[0] == '\0') {
        return nullptr;
    }
    auto inst = std::make_unique<WorldInstance>(world_name);
    WorldInstance* raw = inst.get();
    worlds_.push_back(std::move(inst));
    return reinterpret_cast<IWorldInstance*>(raw);
}

std::uint32_t CWorldRendererMgr::CollectVisibleBatches(
    IWorldInstance* world,
    const WorldVec3& camera_pos,
    float max_view_dist,
    WorldDrawBatch* out_batches,
    std::uint32_t max_batches) const {
    if (world == nullptr || out_batches == nullptr || max_batches == 0) {
        return 0;
    }
    const auto* inst = reinterpret_cast<const WorldInstance*>(world);
    const float max_dist_sq = max_view_dist * max_view_dist;
    std::uint32_t written = 0;

    for (const auto& node : inst->Nodes()) {
        if (!node.pvs_visible) {
            continue;
        }
        if (PointToAABBMinDistSq(camera_pos, node.bounds) <= max_dist_sq) {
            out_batches[written++] = node.batch;
            if (written >= max_batches) {
                break;
            }
        }
    }
    return written;
}

} // namespace cs2::worldrenderer
