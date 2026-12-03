//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Volumetric Fire Environment & Dynamic GPU Constant Buffer
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "fire_environment.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace cs2::client {

namespace {

inline FireFloat4_t PackUintPairToFloat4(uint32_t lo, uint32_t hi) noexcept {
    FireFloat4_t out{};
    std::memcpy(&out.x, &lo, sizeof(lo));
    std::memcpy(&out.y, &hi, sizeof(hi));
    return out;
}

} // namespace

// Reconstructed from client.dll @ 0x180d51310 (CFireEnvironment::ComputeClusterBoundsAndCull)
bool CFireEnvironment::ComputeClusterBoundsAndCull(
    const FireClusterEntry_t& entry,
    float curTime,
    const FireViewFrustum_t& view,
    FireFloat4_t& outBounds) const noexcept {
    if (entry.m_nNodeCount <= 0 || entry.m_flTime != curTime) {
        return false;
    }

    const int32_t count = std::min<int32_t>(entry.m_nNodeCount, static_cast<int32_t>(kMaxFireClusterNodes));
    float cx = 0.0f, cy = 0.0f, cz = 0.0f;
    for (int32_t i = 0; i < count; ++i) {
        cx += entry.m_Nodes[i].x;
        cy += entry.m_Nodes[i].y;
        cz += entry.m_Nodes[i].z;
    }
    const float invCount = 1.0f / static_cast<float>(count);
    cx *= invCount;
    cy *= invCount;
    cz *= invCount;

    float maxDist = 0.0f;
    for (int32_t i = 0; i < count; ++i) {
        const float dx = cx - entry.m_Nodes[i].x;
        const float dy = cy - entry.m_Nodes[i].y;
        const float dz = cz - entry.m_Nodes[i].z;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (dist >= maxDist) {
            maxDist = dist;
        }
    }

    const float radius = maxDist + kFireBoundsMargin;
    outBounds = {cx, cy, cz, radius};

    if (view.fnTestAabb) {
        const float aabbMin[3] = {
            (cx - radius) - view.origin[0],
            (cy - radius) - view.origin[1],
            (cz - radius) - view.origin[2],
        };
        const float aabbMax[3] = {
            (cx + radius) - view.origin[0],
            (cy + radius) - view.origin[1],
            (cz + radius) - view.origin[2],
        };
        return view.fnTestAabb(view.frustumCtx, aabbMin, aabbMax);
    }
    return true;
}

// Reconstructed from client.dll @ 0x180d42ff0 (CFireEnvironment::PopulateFireConstantBuffer)
int32_t CFireEnvironment::PopulateFireConstantBuffer(
    FireConstantBuffer_t& outBuffer,
    float curTime,
    const FireViewFrustum_t* view) const noexcept {
    int32_t activeCount = 0;
    if (view != nullptr) {
        for (std::size_t idx = 0; idx < kMaxFireClusters; ++idx) {
            const FireClusterEntry_t& entry = m_Clusters[idx];
            FireFloat4_t bounds{};
            if (!ComputeClusterBoundsAndCull(entry, curTime, *view, bounds)) {
                continue;
            }

            const int32_t nodeCount = std::min<int32_t>(
                entry.m_nNodeCount, static_cast<int32_t>(kMaxFireClusterNodes));
            for (int32_t k = 0; k < nodeCount; ++k) {
                outBuffer.m_ClusterNodes[activeCount][k] = entry.m_Nodes[k];
            }
            outBuffer.m_ClusterBounds[activeCount] = bounds;
            uint32_t lo = 0, hi = 0;
            std::memcpy(&lo, &entry.m_flStartTime, sizeof(lo));
            std::memcpy(&hi, &entry.m_flEndTime, sizeof(hi));
            outBuffer.m_ClusterMeta[activeCount] = PackUintPairToFloat4(lo, hi);
            ++activeCount;
        }
    }

    outBuffer.m_nActiveFireCount = activeCount;
    outBuffer.m_nVersion = kFireCbFormatVersion;
    return activeCount;
}

} // namespace cs2::client
