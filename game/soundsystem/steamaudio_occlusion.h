//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Steam Audio Baked Occlusion & Spatial Probe Filtering
// Target Binary: steamaudio.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cs2::soundsystem {

inline constexpr float kSteamAudioMinProbeRadius = 0.01f; // 0x3c23d70a

struct ProbeVec3_t {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// Strictly lower-triangular symmetric matrix index used by steamaudio.dll (0x180078ac0)
constexpr std::size_t BakedOcclusionPairIndex(int i, int j) noexcept {
    const int hi = (i > j) ? i : j;
    const int lo = (i < j) ? i : j;
    return static_cast<std::size_t>(lo + ((hi - 1) * hi) / 2);
}

class CSteamAudioBakedOcclusionData {
public:
    void FilterProbePair(
        int i,
        const std::vector<int>& visI,
        int j,
        const std::vector<int>& visJ,
        int filterMode,
        std::vector<float>& outOcclusion) const noexcept;

    void SpatialFilter(
        int filterMode,
        float filterScale,
        float gridSpacing);

    std::vector<ProbeVec3_t> m_ProbePositions;
    std::vector<float>       m_VisibilityMatrix;   // +0x330 (<= 0.0f means clear LOS)
    std::vector<float>       m_RawOcclusion;       // +0x348
    std::vector<float>       m_FilteredOcclusion;  // +0x3a8
};

} // namespace cs2::soundsystem
