#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Valve AVI Codec Wrapper (valve_avi.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::valve_avi {

struct AviStreamParams {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t frame_rate{30};
    std::uint32_t quality{90};
};

class IAviRecorder {
public:
    virtual ~IAviRecorder() = default;
    virtual bool BeginCapture(const char* filename, const AviStreamParams& params) noexcept = 0;
    virtual bool WriteFrame(const std::uint8_t* bgra_pixels, std::uint32_t byte_count) noexcept = 0;
    virtual void EndCapture() noexcept = 0;
};

} // namespace cs2::valve_avi
