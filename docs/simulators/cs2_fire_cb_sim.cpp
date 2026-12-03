//===========================================================================//
// Valve Source 2 Engine - Standalone C++20 Verification Simulator
// Subsystem: CFireEnvironment & BindFireConstantBufferCsgo (client.dll)
// Build Ref: 2026-11-23_26879581 / 2026-12-03_27045800
//===========================================================================//

#include "../../game/client/fire_environment.cpp"

#include <cassert>
#include <iostream>
#include <limits>

namespace {

bool SimpleDistanceFrustumTest(const void* ctx, const float aabbMin[3], const float aabbMax[3]) {
    const float maxRange = *static_cast<const float*>(ctx);
    const float cx = 0.5f * (aabbMin[0] + aabbMax[0]);
    const float cy = 0.5f * (aabbMin[1] + aabbMax[1]);
    const float cz = 0.5f * (aabbMin[2] + aabbMax[2]);
    const float radius = 0.5f * (aabbMax[0] - aabbMin[0]);
    const float dist = std::sqrt(cx * cx + cy * cy + cz * cz);
    return (dist - radius) <= maxRange;
}

} // namespace

int main() {
    using namespace cs2::client;

    CFireEnvironment env{};
    const float curTime = 12.5f;

    // Cluster 0: In-range active Molotov (4 flame nodes around (100, 200, 0))
    auto& c0 = env.m_Clusters[0];
    c0.m_hEntity = 0x00010042u;
    c0.m_bActive = true;
    c0.m_flTime = curTime;
    c0.m_flStartTime = 10.0f;
    c0.m_flEndTime = std::numeric_limits<float>::max();
    c0.m_nNodeCount = 4;
    c0.m_Nodes[0] = {100.0f, 200.0f, 0.0f, 1.0f};
    c0.m_Nodes[1] = {140.0f, 200.0f, 0.0f, 1.0f};
    c0.m_Nodes[2] = {100.0f, 240.0f, 0.0f, 1.0f};
    c0.m_Nodes[3] = {140.0f, 240.0f, 0.0f, 1.0f};

    // Cluster 1: Out-of-range cluster (culled by frustum/range)
    auto& c1 = env.m_Clusters[1];
    c1.m_hEntity = 0x00010099u;
    c1.m_bActive = true;
    c1.m_flTime = curTime;
    c1.m_flStartTime = 11.0f;
    c1.m_flEndTime = std::numeric_limits<float>::max();
    c1.m_nNodeCount = 1;
    c1.m_Nodes[0] = {9000.0f, 9000.0f, 0.0f, 1.0f};

    // Cluster 2: Stale timestamp (ignored by ComputeClusterBoundsAndCull)
    auto& c2 = env.m_Clusters[2];
    c2.m_hEntity = 0x00010100u;
    c2.m_bActive = true;
    c2.m_flTime = 10.0f;
    c2.m_nNodeCount = 2;

    const float viewRange = 1500.0f;
    FireViewFrustum_t view{};
    view.origin[0] = 0.0f;
    view.origin[1] = 0.0f;
    view.origin[2] = 64.0f;
    view.fnTestAabb = &SimpleDistanceFrustumTest;
    view.frustumCtx = &viewRange;

    FireConstantBuffer_t cb{};
    const int32_t activeCount = env.PopulateFireConstantBuffer(cb, curTime, &view);

    assert(activeCount == 1);
    assert(cb.m_nActiveFireCount == 1);
    assert(cb.m_nVersion == kFireCbFormatVersion);
    assert(std::abs(cb.m_ClusterBounds[0].x - 120.0f) < 1e-4f);
    assert(std::abs(cb.m_ClusterBounds[0].y - 220.0f) < 1e-4f);
    // Max distance from centroid (120,220,0) to corners is sqrt(20^2 + 20^2) = 28.28427 + 135.0 = 163.28427
    assert(std::abs(cb.m_ClusterBounds[0].w - (std::sqrt(800.0f) + kFireBoundsMargin)) < 1e-3f);

    std::cout << "[PASS] cs2_fire_cb_sim: CB size=0x" << std::hex << sizeof(cb)
              << " active=" << std::dec << cb.m_nActiveFireCount
              << " bounds=(" << cb.m_ClusterBounds[0].x << ", "
              << cb.m_ClusterBounds[0].y << ", " << cb.m_ClusterBounds[0].z
              << ", r=" << cb.m_ClusterBounds[0].w << ")\n";
    return 0;
}
