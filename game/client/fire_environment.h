//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Volumetric Fire Environment & Dynamic GPU Constant Buffer
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

namespace cs2::client {

inline constexpr std::size_t kMaxFireClusters      = 20;
inline constexpr std::size_t kMaxFireClusterNodes  = 16;
inline constexpr float       kFireBoundsMargin     = 135.0f;
inline constexpr uint32_t    kFireCbShaderToken    = 0xb2d2b412u;
inline constexpr int32_t     kFireCbFormatVersion  = 2;

struct FireFloat4_t {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 0.0f;
};
static_assert(sizeof(FireFloat4_t) == 0x10);

// Per-cluster state inside CFireEnvironment (stride 0x11c = 284 bytes, 4-byte aligned)
struct FireClusterEntry_t {
    uint32_t     m_hEntity;            // +0x00 (CEntityHandle of owning C_Inferno)
    bool         m_bActive;            // +0x04
    uint8_t      m_Pad05[3];           // +0x05
    float        m_flTime;             // +0x08 (matched against curtime)
    float        m_flStartTime;        // +0x0c (packed into m_ClusterMeta[i].x)
    float        m_flEndTime;          // +0x10 (FLT_MAX while burning, set to curtime on destroy)
    uint32_t     m_Pad14;              // +0x14
    int32_t      m_nNodeCount;         // +0x18 (0..16)
    FireFloat4_t m_Nodes[kMaxFireClusterNodes]; // +0x1c .. +0x11c
};
static_assert(sizeof(FireClusterEntry_t) == 0x11c);
static_assert(offsetof(FireClusterEntry_t, m_flEndTime) == 0x10);
static_assert(offsetof(FireClusterEntry_t, m_Nodes) == 0x1c);

// GPU constant buffer uploaded by BindFireConstantBufferCsgo (0x1690 = 5,776 bytes)
struct alignas(16) FireConstantBuffer_t {
    FireFloat4_t m_ClusterBounds[kMaxFireClusters];                         // 0x0000 .. 0x0140
    FireFloat4_t m_ClusterMeta[kMaxFireClusters];                           // 0x0140 .. 0x0280
    FireFloat4_t m_ClusterNodes[kMaxFireClusters][kMaxFireClusterNodes];    // 0x0280 .. 0x1680
    int32_t      m_nActiveFireCount;                                        // 0x1680 .. 0x1684
    int32_t      m_nVersion;                                                // 0x1684 .. 0x1688 (= 2)
    uint8_t      m_Pad[8];                                                  // 0x1688 .. 0x1690
};
static_assert(sizeof(FireConstantBuffer_t) == 0x1690);
static_assert(offsetof(FireConstantBuffer_t, m_ClusterMeta) == 0x140);
static_assert(offsetof(FireConstantBuffer_t, m_ClusterNodes) == 0x280);
static_assert(offsetof(FireConstantBuffer_t, m_nActiveFireCount) == 0x1680);
static_assert(offsetof(FireConstantBuffer_t, m_nVersion) == 0x1684);

struct FireViewFrustum_t {
    float origin[3] = {0.0f, 0.0f, 0.0f};
    // Simplified AABB view-frustum test callback for clean-room simulation
    bool (*fnTestAabb)(const void* frustumCtx, const float aabbMin[3], const float aabbMax[3]) = nullptr;
    const void* frustumCtx = nullptr;
};

class CFireEnvironment {
public:
    bool ComputeClusterBoundsAndCull(
        const FireClusterEntry_t& entry,
        float curTime,
        const FireViewFrustum_t& view,
        FireFloat4_t& outBounds) const noexcept;

    int32_t PopulateFireConstantBuffer(
        FireConstantBuffer_t& outBuffer,
        float curTime,
        const FireViewFrustum_t* view) const noexcept;

    std::array<FireClusterEntry_t, kMaxFireClusters> m_Clusters{};
};

} // namespace cs2::client
