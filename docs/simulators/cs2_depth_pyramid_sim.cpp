// ============================================================================
// Counter-Strike 2 (Source 2) Depth Pyramid & Volumetric Smoke Verification
//
// Verifies clean-room reconstructions against:
//   - CDepthPyramidComputeRenderer::RenderMultiPass (client.dll @ 0x181215820)
//   - CSmokeVoxelGrid::IsVoxelDense6Tap              (client.dll @ 0x1807c45f0)
//   - CSmokeVoxelGrid::ApplyCarvedWorldPositions     (client.dll @ 0x1807c82d7)
//   - CSmokeVolumeSceneObjectDesc::DrawMask          (client.dll @ 0x180d1f050)
// ============================================================================

#include "../../game/scenesystem/depth_pyramid.h"
#include "../../game/scenesystem/volumetric_smoke.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <memory>

int main() {
    using namespace cs2::scenesystem;

    // 1. Depth Pyramid Multi-Pass Plan (1920x1080 full depth -> 960x540 mip 0, 10 mips)
    DepthPyramidTarget_t target{};
    target.m_bForceMultiPass = true;
    target.m_nMipCount = 10;
    target.m_nWidth = 960;
    target.m_nHeight = 540;

    CDepthPyramidComputeRenderer pyramid;
    pyramid.m_nMaxDispatchWidth = 960;
    pyramid.m_nMaxDispatchHeight = 540;
    pyramid.m_pTarget = &target;

    const auto passes = pyramid.BuildMultiPassPlan(2); // 4x MSAA -> log2(4) = 2
    assert(passes.size() == 3);
    assert(passes[0].m_nSrcMip == 0 && passes[0].m_nOutputMipCount == 4 && passes[0].m_nMsaaLog2 == 2);
    assert(passes[0].m_nGroupsX == ((960 + 15) >> 4) * 8);
    assert(passes[0].m_nGroupsY == ((540 + 15) >> 4) * 8);
    assert(passes[1].m_nSrcMip == 4 && passes[1].m_nOutputMipCount == 4 && passes[1].m_nMsaaLog2 == 0);
    assert(passes[2].m_nSrcMip == 8 && passes[2].m_nOutputMipCount == 1);

    // 2. Volumetric Smoke Voxel Grid (32x32x32, 6-tap / 50.0f > 0.2f, carving)
    auto grid = std::make_unique<CSmokeVoxelGrid>();
    grid->SetDetonationPos(1000.0f, 2000.0f, 100.0f);

    // Populate 6 neighbors of (16, 16, 16) with density 25.0f -> norm = 0.5f, avg = 0.5f > 0.2f
    grid->SetVoxelDensity(0, 17, 16, 16, 25.0f);
    grid->SetVoxelDensity(0, 15, 16, 16, 25.0f);
    grid->SetVoxelDensity(0, 16, 17, 16, 25.0f);
    grid->SetVoxelDensity(0, 16, 15, 16, 25.0f);
    grid->SetVoxelDensity(0, 16, 16, 17, 25.0f);
    grid->SetVoxelDensity(0, 16, 16, 15, 25.0f);
    assert(grid->IsVoxelDense6Tap(16, 16, 16));
    assert(!grid->IsVoxelDense6Tap(2, 2, 2));

    std::vector<SmokeCarvedEntry_t> carved;
    grid->ApplyCarvedWorldPositions({{1000.0f, 2000.0f, 100.0f, 1.25f}}, carved);
    assert(carved.size() == 1);
    assert(carved[0].m_nX == 16 && carved[0].m_nY == 16 && carved[0].m_nZ == 16);
    assert(grid->m_Buffer.m_CarvedMask[CSmokeVoxelGrid::MortonEncode3D(16, 16, 16)] == 1);

    const float fadeMid = CSmokeVoxelGrid::ComputeSmoothstepFade(1.5f, 20.0f, 18.0f);
    assert(std::abs(fadeMid - 1.0f) < 1e-4f);

    std::cout << "CS2 DepthPyramid & VolumetricSmoke verification passed ("
              << passes.size() << " compute passes).\n";
    return 0;
}
