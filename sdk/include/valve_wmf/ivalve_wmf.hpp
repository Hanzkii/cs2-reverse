#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Valve Windows Media Foundation (valve_wmf.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::valve_wmf {

struct WmfVideoStreamDesc {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t fps_num{30};
    std::uint32_t fps_den{1};
    std::uint64_t duration_100ns{0};
};

class IWmfVideoDecoder {
public:
    virtual ~IWmfVideoDecoder() = default;
    virtual bool OpenStream(const char* path, WmfVideoStreamDesc& out_desc) noexcept = 0;
    virtual bool DecodeNextFrame(std::uint8_t* rgba_out, std::uint32_t stride_bytes) noexcept = 0;
    virtual void CloseStream() noexcept = 0;
};

} // namespace cs2::valve_wmf
