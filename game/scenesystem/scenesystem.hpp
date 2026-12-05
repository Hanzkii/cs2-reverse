#pragma once

// ============================================================================
// Source 2 Scene System Implementation Header (scenesystem.dll)
// Provenance:
//   CreateInterface:           scenesystem.dll @ 0x1804c7960
//   BinaryProperties_GetValue: scenesystem.dll @ 0x180161cd0
//   ExtractModuleMetadata:     scenesystem.dll @ 0x180162190
//   GetResourceManifests:      scenesystem.dll @ 0x1804c81e0
//   InstallSchemaBindings:     scenesystem.dll @ 0x1804c86d0
// ============================================================================

#include "../../sdk/include/scenesystem/iscenesystem.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::scenesystem {

struct SceneWorldRecord {
    std::string name;
    std::uint64_t rendered_views{0};
    SceneViewDesc last_view{};
};

class CSceneSystem final : public ISceneSystem {
public:
    CSceneSystem() noexcept = default;
    ~CSceneSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    ISceneWorld* CreateSceneWorld(const char* name) override;
    void DestroySceneWorld(ISceneWorld* world) override;
    void RenderView(ISceneWorld* world, const SceneViewDesc& view) override;

    [[nodiscard]] std::uint32_t GetWorldCount() const noexcept {
        return static_cast<std::uint32_t>(worlds_.size());
    }

private:
    bool initialized_{false};
    std::vector<std::unique_ptr<SceneWorldRecord>> worlds_;
};

} // namespace cs2::scenesystem
