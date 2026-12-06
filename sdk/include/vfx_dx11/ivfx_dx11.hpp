#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - VFX DX11 Shader Compiler Bridge (vfx_dx11.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>
#include <string_view>

namespace cs2::vfx_dx11 {

inline constexpr std::string_view kInterfaceToken = "VFX_DLL_001";

enum class ShaderStage : std::uint32_t {
    Vertex = 0,
    Pixel = 1,
    Geometry = 2,
    Hull = 3,
    Domain = 4,
    Compute = 5
};

struct ShaderCompileRequest {
    ShaderStage stage{ShaderStage::Pixel};
    std::uint32_t feature_flags{0};
    const char* source_name{nullptr};
    const char* entry_point{nullptr};
};

class IVfxCompiler {
public:
    virtual ~IVfxCompiler() = default;
    virtual bool CompileShader(const ShaderCompileRequest& req, std::uint32_t& out_bytecode_size) noexcept = 0;
    virtual std::uint32_t GetShaderModelVersion() const noexcept = 0;
};

} // namespace cs2::vfx_dx11
