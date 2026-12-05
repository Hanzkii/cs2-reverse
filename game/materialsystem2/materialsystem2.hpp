#pragma once

// ============================================================================
// Source 2 Material System 2 Implementation Header (materialsystem2.dll)
// Provenance:
//   CreateInterface:           materialsystem2.dll @ 0x180099200
//   InstallSchemaBindings:     materialsystem2.dll @ 0x180099cc0
//   GetResourceManifests:      materialsystem2.dll @ 0x180099990
//   CMaterial2::GetName:       materialsystem2.dll @ 0x18000b350
//   CMaterial2::GetShaderName: materialsystem2.dll @ 0x18000b5e0
//   CMaterial2::GetMaterialId: materialsystem2.dll @ 0x18000b880
// ============================================================================

#include "../../sdk/include/materialsystem2/imaterialsystem2.hpp"
#include <memory>
#include <string>
#include <unordered_map>

namespace cs2::materialsystem2 {

class CMaterial2Instance final : public IMaterial2Instance {
public:
    CMaterial2Instance(std::string name, std::string shader_name, std::int32_t id) noexcept;
    ~CMaterial2Instance() override = default;

    const char* GetName() const override { return name_.c_str(); }
    const char* GetShaderName() const override { return shader_name_.c_str(); }
    std::uint8_t GetFlags() const override { return flags_; }
    std::int32_t GetMaterialId() const override { return material_id_; }
    void IncrementRefCount() override { ++ref_count_; }

private:
    std::string name_;
    std::string shader_name_;
    std::int32_t material_id_{0};
    std::uint8_t flags_{0};
    std::uint32_t ref_count_{1};
};

class CMaterialSystem2 final : public IMaterialSystem2Runtime {
public:
    CMaterialSystem2() noexcept = default;
    ~CMaterialSystem2() override = default;

    bool Init() override;
    void Shutdown() override;
    IMaterial2Instance* FindOrCreateMaterialFromResource(const char* material_resource_name) override;
    void ForceReloadShaders() override;
    void SetTonemapParameters(const PostProcessingTonemapParameters_t& params) override;
    PostProcessingTonemapParameters_t GetTonemapParameters() const override;

private:
    bool initialized_{false};
    std::int32_t next_material_id_{1};
    std::uint32_t shader_reload_epoch_{0};
    PostProcessingTonemapParameters_t tonemap_{};
    std::unordered_map<std::string, std::unique_ptr<CMaterial2Instance>> materials_;
};

} // namespace cs2::materialsystem2
