#pragma once

// ============================================================================
// Source 2 Scene File Cache Implementation Header (scenefilecache.dll)
// Provenance:
//   CreateInterface:           scenefilecache.dll @ 0x18009ca40
//   GetResourceManifests:      scenefilecache.dll @ 0x1800a0b00
//   InstallSchemaBindings:     scenefilecache.dll @ 0x1800a0610
// ============================================================================

#include "../../sdk/include/scenefilecache/iscenefilecache.hpp"
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::scenefilecache {

struct CachedScenePayload {
    std::string scene_path;
    SceneImageEntry_t entry{};
    std::vector<std::uint8_t> data;
};

class CSceneFileCache final : public ISceneFileCache {
public:
    CSceneFileCache() noexcept = default;
    ~CSceneFileCache() override = default;

    void RegisterScene(const char* filename, std::uint32_t crc, const std::vector<std::uint8_t>& payload);

    std::size_t GetSceneCount() const override;
    std::size_t GetSceneBufferSize(const char* filename) const override;
    bool GetSceneData(const char* filename, std::uint8_t* buf, std::size_t buf_size) const override;
    bool GetSceneCachedData(const char* filename, SceneImageEntry_t* out_entry) const override;
    void Reload() override;

private:
    static std::string NormalizeScenePath(const char* filename);

    std::unordered_map<std::string, CachedScenePayload> scenes_;
};

} // namespace cs2::scenefilecache
