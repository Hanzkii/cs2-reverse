#include "vfx_dx11.hpp"
#include <string_view>

namespace game::vfx_dx11 {

bool CVfxDx11Compiler::CompileShader(const cs2::vfx_dx11::ShaderCompileRequest& req, std::uint32_t& out_bytecode_size) noexcept {
    if (!req.source_name || !req.entry_point) {
        out_bytecode_size = 0;
        return false;
    }
    out_bytecode_size = 256;
    return true;
}

std::uint32_t CVfxDx11Compiler::GetShaderModelVersion() const noexcept {
    return 50; // SM 5.0
}

void* CreateVfxDx11Interface(const char* name, int* return_code) noexcept {
    static CVfxDx11Compiler instance;
    if (name && std::string_view{name} == cs2::vfx_dx11::kInterfaceToken) {
        if (return_code) *return_code = 0;
        return &instance;
    }
    if (return_code) *return_code = 1;
    return nullptr;
}

} // namespace game::vfx_dx11
