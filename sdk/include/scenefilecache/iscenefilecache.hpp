#pragma once

// ============================================================================
// Source 2 Scene File Cache SDK Interface (scenefilecache.dll)
// Target Binary: scenefilecache.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace cs2::scenefilecache {

inline constexpr const char* SCENEFILECACHE_INTERFACE_VERSION = "SceneFileCache002";

/// Compiled VCD choreography header descriptor.
struct SceneImageHeader_t {
    std::uint32_t id{0};
    std::uint32_t version{0};
    std::uint32_t num_scenes{0};
    std::uint32_t num_strings{0};
    std::uint32_t entry_offset{0};
};

/// Individual scene cache entry metadata.
struct SceneImageEntry_t {
    std::uint32_t crc{0};
    std::uint32_t data_offset{0};
    std::uint32_t data_size{0};
    std::uint32_t summary_offset{0};
};

/// Pure virtual interface for Source 2 `SceneFileCache002` (`scenefilecache.dll`).
class ISceneFileCache {
public:
    virtual ~ISceneFileCache() = default;

    /// Returns total cached choreography scene count in the loaded scenes.image / cache.
    virtual std::size_t GetSceneCount() const = 0;

    /// Returns the uncompressed byte size of a compiled choreography scene (`.vcd_c`).
    virtual std::size_t GetSceneBufferSize(const char* filename) const = 0;

    /// Copies a cached choreography scene payload into a caller-supplied buffer.
    virtual bool GetSceneData(const char* filename, std::uint8_t* buf, std::size_t buf_size) const = 0;

    /// Checks whether scene data exists in the active cache.
    virtual bool GetSceneCachedData(const char* filename, SceneImageEntry_t* out_entry) const = 0;

    /// Reloads scene cache entries and invalidates stale choreography handles.
    virtual void Reload() = 0;
};

} // namespace cs2::scenefilecache
