//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Depth Pyramid & GPU Occlusion Culling
// Provenance:
//   CDepthPyramidComputeRenderer::RenderMultiPass: client.dll @ 0x181215820
//===========================================================================//

#include "depth_pyramid.h"

#include <algorithm>

namespace cs2::scenesystem {

uint32_t CDepthPyramidComputeRenderer::MapMsaaSampleEnum(int32_t sampleEnum) noexcept {
    switch (sampleEnum) {
    case 1: return 2;
    case 2: return 4;
    case 3: return 6;
    case 4: return 8;
    case 5: return 16;
    default: return 1;
    }
}

uint32_t CDepthPyramidComputeRenderer::Log2Uint(uint32_t value) noexcept {
    uint32_t result = 0;
    while (value > 1) {
        value >>= 1;
        ++result;
    }
    return result;
}

std::vector<DepthPyramidPassDispatch_t> CDepthPyramidComputeRenderer::BuildMultiPassPlan(
    int32_t msaaSampleEnum) const noexcept {
    std::vector<DepthPyramidPassDispatch_t> passes;
    if (m_pTarget == nullptr || m_pTarget->m_nMipCount <= 1) {
        return passes;
    }

    const int32_t stopMip = static_cast<int32_t>(m_pTarget->m_nMipCount) - 1;
    const uint32_t msaaSamples = MapMsaaSampleEnum(msaaSampleEnum);
    const uint32_t msaaLog2 = Log2Uint(msaaSamples);

    int32_t mip = 0;
    while (mip < stopMip) {
        const uint32_t shift = static_cast<uint32_t>(mip) & 0x1FU;
        const int32_t mipW = std::max<int32_t>(1, m_pTarget->m_nWidth >> shift);
        const int32_t mipH = std::max<int32_t>(1, m_pTarget->m_nHeight >> shift);

        const int32_t remaining = stopMip - mip;
        const uint32_t outMips = static_cast<uint32_t>(
            std::clamp<int32_t>(remaining, 1, static_cast<int32_t>(kDepthPyramidMaxMipsPerPass)));

        const int32_t maxDispW = std::max<int32_t>(1, m_nMaxDispatchWidth >> shift);
        const int32_t maxDispH = std::max<int32_t>(1, m_nMaxDispatchHeight >> shift);
        const int32_t dispW = std::min<int32_t>(mipW, maxDispW);
        const int32_t dispH = std::min<int32_t>(mipH, maxDispH);

        DepthPyramidPassDispatch_t pass{};
        pass.m_nSrcMip         = static_cast<uint32_t>(mip);
        pass.m_nOutputMipCount = outMips;
        pass.m_nMipWidth       = static_cast<uint32_t>(mipW);
        pass.m_nMipHeight      = static_cast<uint32_t>(mipH);
        pass.m_nGroupsX        = static_cast<uint32_t>(((dispW + 15) >> 4) * 8);
        pass.m_nGroupsY        = static_cast<uint32_t>(((dispH + 15) >> 4) * 8);
        pass.m_nGroupsZ        = 1;
        pass.m_nMsaaLog2       = (mip == 0 && msaaSamples >= 2) ? msaaLog2 : 0;
        if (mip == 0) {
            pass.m_flInvMip0W = 1.0f / static_cast<float>(mipW);
            pass.m_flInvMip0H = 1.0f / static_cast<float>(mipH);
        }

        passes.push_back(pass);
        mip += static_cast<int32_t>(kDepthPyramidMaxMipsPerPass);
    }

    return passes;
}

} // namespace cs2::scenesystem
