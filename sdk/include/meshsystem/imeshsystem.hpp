#pragma once

// ============================================================================
// Source 2 Mesh System SDK Interface (meshsystem.dll)
// Target Binary: meshsystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::meshsystem {

inline constexpr const char* MESHSYSTEM_INTERFACE_VERSION = "MeshSystem001";

struct CMorphSetData {
    std::uint32_t morph_set_id{0};   // +0x0000
    std::uint32_t flex_desc_count{0}; // +0x0004
    std::uint64_t reserved{0};       // +0x0008
    std::int32_t width{0};           // +0x0010
    std::int32_t height{0};          // +0x0014
};

struct MeshVertexBufferDesc {
    std::uint32_t vertex_count{0};
    std::uint32_t vertex_stride{0};
    std::uint32_t index_count{0};
    std::uint32_t lod_level{0};
};

class IMeshResource;

/// Pure virtual interface for Source 2 `MeshSystem001` (`meshsystem.dll`).
class IMeshSystem {
public:
    virtual ~IMeshSystem() = default;

    /// Initializes mesh streaming pools and morph/flex controller evaluators.
    virtual bool Init() = 0;

    /// Shuts down mesh caches and releases vertex/index buffer descriptors.
    virtual void Shutdown() = 0;

    /// Finds or streams a compiled `.vmdl_c` / `.vmesh_c` resource.
    virtual IMeshResource* FindOrCreateMesh(const char* mesh_name) = 0;

    /// Evaluates flex rules into active morph target weights.
    virtual void EvaluateFlexRules(std::uint32_t morph_set_id, const float* flex_inputs, float* out_weights, std::uint32_t count) const = 0;

    /// Returns total loaded mesh count.
    virtual std::uint32_t GetLoadedMeshCount() const = 0;
};

} // namespace cs2::meshsystem
