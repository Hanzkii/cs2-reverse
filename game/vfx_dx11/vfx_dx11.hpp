#pragma once

#include "../../sdk/include/vfx_dx11/ivfx_dx11.hpp"

namespace game::vfx_dx11 {

class CVfxDx11Compiler final : public cs2::vfx_dx11::IVfxCompiler {
public:
    bool CompileShader(const cs2::vfx_dx11::ShaderCompileRequest& req, std::uint32_t& out_bytecode_size) noexcept override;
    std::uint32_t GetShaderModelVersion() const noexcept override;
};

void* CreateVfxDx11Interface(const char* name, int* return_code) noexcept;

} // namespace game::vfx_dx11
