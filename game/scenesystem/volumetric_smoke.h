//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Volumetric Smoke Voxel Grid
// Provenance:
//   IsVoxelDense6Tap:         client.dll @ 0x1807c45f0
//   DeserializeVoxelFrameData: client.dll @ 0x1807c82d7
//   CSmokeVolumeSceneObjectDesc::DrawMask: client.dll @ 0x180d1f050
//===========================================================================//

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace cs2::scenesystem {

inline constexpr uint32_t kSmokeGridDim              = 32;
inline constexpr uint32_t kSmokeGridTotalVoxels      = 32768; // 0x8000
inline constexpr uint32_t kSmokeBitmaskWords         = 512;   // 0x200
inline constexpr float    kSmokeVoxelSize            = 20.0f;
inline constexpr float    kSmokeVoxelInvSize         = 0.05f;
inline constexpr float    kSmokeGridCenterOffset     = 16.0f;
inline constexpr float    kSmokeDensityNormScale     = 50.0f; // client.dll @ 0x1807c45f0
inline constexpr float    kSmoke6TapThreshold        = 0.2f;  // client.dll @ 0x1807c45f0
inline constexpr uint32_t kSmokeMaxMaskDrawInstances = 256;   // client.dll @ 0x180d1f050

struct SmokeVoxelCell_t {
    float    m_flDensity = 0.0f; // +0x00 (normalized by / 50.0f in 6-tap check)
    uint32_t m_nFlags    = 0;    // +0x04
    uint32_t m_nPad0     = 0;    // +0x08
    uint32_t m_nPad1     = 0;    // +0x0C
};
static_assert(sizeof(SmokeVoxelCell_t) == 0x10, "SmokeVoxelCell_t must match 0x10 stride");

struct SmokeCarvedEntry_t {
    uint8_t m_nX          = 0;
    uint8_t m_nY          = 0;
    uint8_t m_nZ          = 0;
    uint8_t m_nPad        = 0;
    float   m_flTimestamp = 0.0f;
};

struct SmokeVoxelBuffer_t {
    uint8_t  m_Header[0x1008]{};
    uint64_t m_OccupancyBitmask[2][kSmokeBitmaskWords]{}; // +0x1008 (0x2000 bytes)
    SmokeVoxelCell_t m_Voxels[2][kSmokeGridTotalVoxels]{}; // +0x3008 (0x100000 bytes)
    uint8_t  m_CarvedMask[kSmokeGridTotalVoxels]{};        // +0x103008
};
static_assert(offsetof(SmokeVoxelBuffer_t, m_OccupancyBitmask) == 0x1008, "bitmask offset");
static_assert(offsetof(SmokeVoxelBuffer_t, m_Voxels) == 0x3008, "voxels offset");
static_assert(offsetof(SmokeVoxelBuffer_t, m_CarvedMask) == 0x103008, "carved mask offset");

class CSmokeVoxelGrid {
public:
    CSmokeVoxelGrid() = default;

    // 3D Morton encoding matching client.dll @ 0x1807c45f0 / 0x1807c82d7
    [[nodiscard]] static uint32_t Part1By2(uint32_t v) noexcept;
    [[nodiscard]] static uint32_t MortonEncode3D(uint32_t x, uint32_t y, uint32_t z) noexcept;

    void SetDetonationPos(float x, float y, float z) noexcept;
    void SetVoxelDensity(int32_t bufferIdx, uint32_t x, uint32_t y, uint32_t z, float density) noexcept;

    // Reconstructed from client.dll @ 0x1807c45f0
    [[nodiscard]] bool IsVoxelDense6Tap(uint32_t x, uint32_t y, uint32_t z) const noexcept;

    // Reconstructed from client.dll @ 0x1807c82d7
    void ApplyCarvedWorldPositions(
        const std::vector<std::array<float, 4>>& worldPosAndTime,
        std::vector<SmokeCarvedEntry_t>& outEntries) noexcept;

    // Reconstructed from client.dll @ 0x180d1f050
    [[nodiscard]] static float ComputeSmoothstepFade(float age, float fadeStart, float fadeEnd) noexcept;

    int32_t            m_nActiveBuffer = 0;
    std::array<float, 3> m_vDetonationPos{0.0f, 0.0f, 0.0f};
    SmokeVoxelBuffer_t m_Buffer{};
};

} // namespace cs2::scenesystem
