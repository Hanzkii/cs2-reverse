#pragma once

// ============================================================================
// Source 2 Material System 2 SDK Interface (materialsystem2.dll)
// Target Binary: materialsystem2.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::materialsystem2 {

inline constexpr const char* MATERIALSYSTEM2_INTERFACE_VERSION = "VMaterialSystem2_001";

struct PostProcessingTonemapParameters_t {
    float exposure_bias{0.0f};      // +0x0000
    float exposure_speed_up{1.0f};  // +0x0004
    float min_exposure{0.25f};      // +0x0008
    float max_exposure{4.0f};       // +0x000C
    float bloom_scale{0.25f};       // +0x0010
};

class IMaterial2Instance {
public:
    virtual ~IMaterial2Instance() = default;
    virtual const char* GetName() const = 0;
    virtual const char* GetShaderName() const = 0;
    virtual std::uint8_t GetFlags() const = 0;
    virtual std::int32_t GetMaterialId() const = 0;
    virtual void IncrementRefCount() = 0;
};

/// Pure virtual interface for Source 2 `VMaterialSystem2_001` (`materialsystem2.dll`).
class IMaterialSystem2Runtime {
public:
    virtual ~IMaterialSystem2Runtime() = default;

    /// Initializes shader caches and compiled material `.vmat_c` tables.
    virtual bool Init() = 0;

    /// Shuts down material caches and frees shader bindings.
    virtual void Shutdown() = 0;

    /// Finds or loads a compiled `.vmat_c` material resource.
    virtual IMaterial2Instance* FindOrCreateMaterialFromResource(const char* material_resource_name) = 0;

    /// Reloads compiled shaders from `.vcs` shader packages.
    virtual void ForceReloadShaders() = 0;

    /// Applies HDR tonemap and bloom post-processing parameters.
    virtual void SetTonemapParameters(const PostProcessingTonemapParameters_t& params) = 0;

    /// Returns current HDR tonemap parameters.
    virtual PostProcessingTonemapParameters_t GetTonemapParameters() const = 0;
};

} // namespace cs2::materialsystem2
