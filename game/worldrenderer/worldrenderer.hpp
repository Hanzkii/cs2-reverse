#pragma once

// ============================================================================
// Source 2 World Renderer Implementation Header (worldrenderer.dll)
// Provenance:
//   CreateInterface:           worldrenderer.dll @ 0x1800fd680
//   BinaryProperties_GetValue: worldrenderer.dll @ 0x18002ec60
//   ExtractModuleMetadata:     worldrenderer.dll @ 0x18002f0b0
//   GetResourceManifests:      worldrenderer.dll @ 0x1800ff270
//   InstallSchemaBindings:     worldrenderer.dll @ 0x1800ff5a0
// ============================================================================

#include "../../sdk/include/worldrenderer/iworldrenderer.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::worldrenderer {

struct WorldClusterNode {
    WorldNodeBounds bounds{};
    WorldDrawBatch batch{};
    bool pvs_visible{true};
};

class WorldInstance final {
public:
    explicit WorldInstance(std::string name) noexcept : name_(std::move(name)) {}

    [[nodiscard]] const std::string& Name() const noexcept { return name_; }
    void AddClusterNode(const WorldClusterNode& node) { nodes_.push_back(node); }
    [[nodiscard]] const std::vector<WorldClusterNode>& Nodes() const noexcept { return nodes_; }

private:
    std::string name_;
    std::vector<WorldClusterNode> nodes_;
};

class CWorldRendererMgr final : public IWorldRendererMgr {
public:
    CWorldRendererMgr() noexcept = default;
    ~CWorldRendererMgr() override = default;

    bool Init() override;
    void Shutdown() override;
    IWorldInstance* LoadWorld(const char* world_name) override;
    std::uint32_t CollectVisibleBatches(
        IWorldInstance* world,
        const WorldVec3& camera_pos,
        float max_view_dist,
        WorldDrawBatch* out_batches,
        std::uint32_t max_batches) const override;

private:
    bool initialized_{false};
    std::vector<std::unique_ptr<WorldInstance>> worlds_;
};

} // namespace cs2::worldrenderer
