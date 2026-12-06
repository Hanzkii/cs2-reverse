#pragma once

#include "../../sdk/include/valve_wmf/ivalve_wmf.hpp"

namespace game::valve_wmf {

class CWmfVideoDecoder final : public cs2::valve_wmf::IWmfVideoDecoder {
public:
    bool OpenStream(const char* path, cs2::valve_wmf::WmfVideoStreamDesc& out_desc) noexcept override;
    bool DecodeNextFrame(std::uint8_t* rgba_out, std::uint32_t stride_bytes) noexcept override;
    void CloseStream() noexcept override;

private:
    bool stream_open_{false};
    cs2::valve_wmf::WmfVideoStreamDesc desc_{};
};

} // namespace game::valve_wmf
