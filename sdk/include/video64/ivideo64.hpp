#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Video64 Playback & YUV/Audio Engine (video64.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::video64 {

struct YuvFramePlane {
    std::uint32_t width{0};
    std::uint32_t height{0};
    std::uint32_t y_stride{0};
    std::uint32_t uv_stride{0};
};

class IVideoPlayer {
public:
    virtual ~IVideoPlayer() = default;
    virtual bool LoadMedia(const char* uri) noexcept = 0;
    virtual bool AdvancePlayback(double delta_seconds) noexcept = 0;
    virtual bool ConvertYuvToRgb(const YuvFramePlane& plane, std::uint8_t* rgb_out) noexcept = 0;
    virtual void Stop() noexcept = 0;
};

} // namespace cs2::video64
