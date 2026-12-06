#include "valve_wmf.hpp"

namespace game::valve_wmf {

bool CWmfVideoDecoder::OpenStream(const char* path, cs2::valve_wmf::WmfVideoStreamDesc& out_desc) noexcept {
    if (!path || path[0] == '\0') {
        return false;
    }
    desc_ = {1920, 1080, 60, 1, 0};
    out_desc = desc_;
    stream_open_ = true;
    return true;
}

bool CWmfVideoDecoder::DecodeNextFrame(std::uint8_t* rgba_out, std::uint32_t stride_bytes) noexcept {
    if (!stream_open_ || !rgba_out || stride_bytes < desc_.width * 4U) {
        return false;
    }
    return true;
}

void CWmfVideoDecoder::CloseStream() noexcept {
    stream_open_ = false;
    desc_ = {};
}

} // namespace game::valve_wmf
