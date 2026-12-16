//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Volumetric Smoke Voxel Grid
// Provenance:
//   IsVoxelDense6Tap:         client.dll @ 0x1807c45f0
//   DeserializeVoxelFrameData: client.dll @ 0x1807c82d7
//   CSmokeVolumeSceneObjectDesc::DrawMask: client.dll @ 0x180d1f050
//===========================================================================//

#include "volumetric_smoke.h"

#include <algorithm>
#include <cmath>

namespace cs2::scenesystem {

uint32_t CSmokeVoxelGrid::Part1By2(uint32_t v) noexcept {
    v &= 0xFFU;
    v = (v | (v << 8)) & 0x0300F00FU;
    v = (v ^ (v << 4)) & 0x030C30C3U;
    v = (v ^ (v << 2)) & 0x09249249U;
    return v;
}

uint32_t CSmokeVoxelGrid::MortonEncode3D(uint32_t x, uint32_t y, uint32_t z) noexcept {
    return Part1By2(x) + (Part1By2(y) << 1) + (Part1By2(z) << 2);
}

void CSmokeVoxelGrid::SetDetonationPos(float x, float y, float z) noexcept {
    m_vDetonationPos = {x, y, z};
}

void CSmokeVoxelGrid::SetVoxelDensity(int32_t bufferIdx, uint32_t x, uint32_t y, uint32_t z, float density) noexcept {
    if (bufferIdx < 0 || bufferIdx > 1 || x >= kSmokeGridDim || y >= kSmokeGridDim || z >= kSmokeGridDim) {
        return;
    }
    const uint32_t morton = MortonEncode3D(x, y, z);
    if (morton >= kSmokeGridTotalVoxels) {
        return;
    }
    const uint32_t wordIdx = morton >> 6;
    const uint32_t bitIdx = morton & 0x3FU;
    if (density > 0.0f) {
        m_Buffer.m_OccupancyBitmask[bufferIdx][wordIdx] |= (1ULL << bitIdx);
    } else {
        m_Buffer.m_OccupancyBitmask[bufferIdx][wordIdx] &= ~(1ULL << bitIdx);
    }
    m_Buffer.m_Voxels[bufferIdx][morton].m_flDensity = density;
}

bool CSmokeVoxelGrid::IsVoxelDense6Tap(uint32_t x, uint32_t y, uint32_t z) const noexcept {
    static constexpr int8_t kOffsets[6][3] = {
        { 1,  0,  0}, {-1,  0,  0},
        { 0,  1,  0}, { 0, -1,  0},
        { 0,  0,  1}, { 0,  0, -1},
    };

    float sum = 0.0f;
    for (const auto& off : kOffsets) {
        const uint32_t nx = static_cast<uint32_t>(static_cast<int32_t>(x) + off[0]) & 0xFFU;
        const uint32_t ny = static_cast<uint32_t>(static_cast<int32_t>(y) + off[1]) & 0xFFU;
        const uint32_t nz = static_cast<uint32_t>(static_cast<int32_t>(z) + off[2]) & 0xFFU;
        const uint32_t morton = MortonEncode3D(nx, ny, nz);
        if (morton < kSmokeGridTotalVoxels) {
            const uint64_t word = m_Buffer.m_OccupancyBitmask[m_nActiveBuffer][morton >> 6];
            if (((word >> (morton & 0x3FU)) & 1ULL) != 0ULL) {
                const float norm = std::clamp(
                    m_Buffer.m_Voxels[m_nActiveBuffer][morton].m_flDensity / kSmokeDensityNormScale,
                    0.0f, 1.0f);
                sum += norm;
            }
        }
    }
    return (sum / 6.0f) > kSmoke6TapThreshold;
}

void CSmokeVoxelGrid::ApplyCarvedWorldPositions(
    const std::vector<std::array<float, 4>>& worldPosAndTime,
    std::vector<SmokeCarvedEntry_t>& outEntries) noexcept {
    for (const auto& prev : outEntries) {
        const uint32_t morton = MortonEncode3D(prev.m_nX, prev.m_nY, prev.m_nZ);
        if (morton < kSmokeGridTotalVoxels) {
            m_Buffer.m_CarvedMask[morton] = 0;
        }
    }
    outEntries.clear();

    for (const auto& pt : worldPosAndTime) {
        const int32_t vx = static_cast<int32_t>(
            std::floor((pt[0] - m_vDetonationPos[0]) * kSmokeVoxelInvSize + kSmokeGridCenterOffset));
        const int32_t vy = static_cast<int32_t>(
            std::floor((pt[1] - m_vDetonationPos[1]) * kSmokeVoxelInvSize + kSmokeGridCenterOffset));
        const int32_t vz = static_cast<int32_t>(
            std::floor((pt[2] - m_vDetonationPos[2]) * kSmokeVoxelInvSize + kSmokeGridCenterOffset));
        if (vx < 0 || vx >= static_cast<int32_t>(kSmokeGridDim) ||
            vy < 0 || vy >= static_cast<int32_t>(kSmokeGridDim) ||
            vz < 0 || vz >= static_cast<int32_t>(kSmokeGridDim)) {
            continue;
        }
        SmokeCarvedEntry_t entry{};
        entry.m_nX = static_cast<uint8_t>(vx);
        entry.m_nY = static_cast<uint8_t>(vy);
        entry.m_nZ = static_cast<uint8_t>(vz);
        entry.m_flTimestamp = pt[3];
        outEntries.push_back(entry);

        const uint32_t morton = MortonEncode3D(entry.m_nX, entry.m_nY, entry.m_nZ);
        if (morton < kSmokeGridTotalVoxels) {
            m_Buffer.m_CarvedMask[morton] = 1;
        }
    }
}

float CSmokeVoxelGrid::ComputeSmoothstepFade(float age, float fadeStart, float fadeEnd) noexcept {
    const float tIn  = std::clamp((age - 0.1f) / 1.4f, 0.0f, 1.0f);
    const float tOut = std::clamp((age - fadeStart) / (fadeEnd - fadeStart), 0.0f, 1.0f);
    const float sIn  = (3.0f - 2.0f * tIn) * tIn * tIn;
    const float sOut = (3.0f - 2.0f * tOut) * tOut * tOut;
    return sIn * sOut;
}

} // namespace cs2::scenesystem
