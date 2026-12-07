#pragma once

// ============================================================================
// Source 2 Mesh System Implementation Header (meshsystem.dll)
// Provenance:
//   CreateInterface:           meshsystem.dll @ 0x180101e80
//   BinaryProperties_GetValue: meshsystem.dll @ 0x1800300d0
//   ExtractModuleMetadata:     meshsystem.dll @ 0x180030520
//   GetResourceManifests:      meshsystem.dll @ 0x180103a80
//   InstallSchemaBindings:     meshsystem.dll @ 0x180103cd0
// ============================================================================

#include "../../sdk/include/meshsystem/imeshsystem.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::meshsystem {

struct MeshResourceRecord {
    std::string name;
    MeshVertexBufferDesc vb_desc{};
    CMorphSetData morph_set{};
};

/**
 * @brief Deserialized MDAT bone entry (0x60 = 96 bytes in memory).
 * Reconstructed from meshsystem.dll @ SkeletonBoneBounds_t::Deserialize (0x1800894d0).
 */
struct SkeletonBoneBounds_t {
    std::string m_boneName;
    std::string m_parentName;
    float m_invBindPose[12]{
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f
    };
    float m_bboxMin[3]{0.0f, 0.0f, 0.0f};
    float m_bboxMax[3]{0.0f, 0.0f, 0.0f};
    float m_flSphereRadius{0.0f};
};

class CMeshSystem final : public IMeshSystem {
public:
    CMeshSystem() noexcept = default;
    ~CMeshSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    IMeshResource* FindOrCreateMesh(const char* mesh_name) override;
    void EvaluateFlexRules(std::uint32_t morph_set_id, const float* flex_inputs, float* out_weights, std::uint32_t count) const override;
    std::uint32_t GetLoadedMeshCount() const override;

    void RegisterMorphSet(std::uint32_t morph_set_id, std::int32_t width, std::int32_t height);

private:
    bool initialized_{false};
    std::unordered_map<std::string, std::unique_ptr<MeshResourceRecord>> meshes_;
    std::unordered_map<std::uint32_t, CMorphSetData> morph_sets_;
};

} // namespace cs2::meshsystem
