//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Depth Pyramid & GPU Occlusion Culling
// Provenance:
//   CDepthPyramidComputeRenderer::RenderMultiPass: client.dll @ 0x181215820
//   CRenderingPipelineCsgo::SetupDepthPyramid:     client.dll @ 0x1811d89ca
//   CSceneSystem::InitGfxObjects (scenesysPyramid): scenesystem.dll @ 0x1800c07e0
//===========================================================================//

#pragma once

#include <cstdint>
#include <vector>

namespace cs2::scenesystem {

inline constexpr uint32_t kDepthPyramidMaxMipsPerPass = 4;
inline constexpr uint32_t kDepthPyramidTileSize       = 16;
inline constexpr uint32_t kDepthPyramidGroupScale     = 8;
inline constexpr uint32_t kSceneSysPyramidVertCount   = 5;
inline constexpr uint32_t kSceneSysPyramidIndexCount  = 18;
inline constexpr uint64_t kDepthPyramidViewFlags      = 0x30004ULL;

struct DepthPyramidTarget_t {
    bool     m_bForceMultiPass  = false; // +0x00
    uint32_t m_nMipCount        = 0;     // +0x04
    int32_t  m_nWidth           = 0;     // +0x08 (mip 0 width, half full depth)
    int32_t  m_nHeight          = 0;     // +0x0C (mip 0 height)
    void*    m_hPyramidTexture  = nullptr; // +0x10
    void*    m_hPyramidSRV      = nullptr; // +0x18
};

struct DepthPyramidPassDispatch_t {
    uint32_t m_nSrcMip         = 0;
    uint32_t m_nOutputMipCount = 0;
    uint32_t m_nMipWidth       = 0;
    uint32_t m_nMipHeight      = 0;
    uint32_t m_nGroupsX        = 0;
    uint32_t m_nGroupsY        = 0;
    uint32_t m_nGroupsZ        = 1;
    uint32_t m_nMsaaLog2       = 0;
    float    m_flInvMip0W      = 0.0f;
    float    m_flInvMip0H      = 0.0f;
};

class CDepthPyramidComputeRenderer {
public:
    CDepthPyramidComputeRenderer() noexcept = default;
    virtual ~CDepthPyramidComputeRenderer() = default;

    // Reconstructed from client.dll @ 0x181215820
    [[nodiscard]] std::vector<DepthPyramidPassDispatch_t> BuildMultiPassPlan(
        int32_t msaaSampleEnum) const noexcept;

    [[nodiscard]] static uint32_t MapMsaaSampleEnum(int32_t sampleEnum) noexcept;
    [[nodiscard]] static uint32_t Log2Uint(uint32_t value) noexcept;

    int32_t               m_nReprojectionMode  = 0;       // +0x08
    int32_t               m_nMaxDispatchWidth  = 0;       // +0x18
    int32_t               m_nMaxDispatchHeight = 0;       // +0x1C
    void*                 m_pSinglePassRes     = nullptr; // +0x30
    void*                 m_hSourceDepthTex    = nullptr; // +0x38
    DepthPyramidTarget_t* m_pTarget            = nullptr; // +0x40
};

} // namespace cs2::scenesystem
