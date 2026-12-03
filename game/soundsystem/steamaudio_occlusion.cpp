//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Steam Audio Baked Occlusion & Spatial Probe Filtering
// Target Binary: steamaudio.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "steamaudio_occlusion.h"

#include <algorithm>
#include <cmath>

namespace cs2::soundsystem {

// Reconstructed from steamaudio.dll @ 0x180078ac0 (CSteamAudioBakedOcclusionData::FilterProbePair)
void CSteamAudioBakedOcclusionData::FilterProbePair(
    int i,
    const std::vector<int>& visI,
    int j,
    const std::vector<int>& visJ,
    int filterMode,
    std::vector<float>& outOcclusion) const noexcept {
    if (i == j) {
        const std::size_t idx = BakedOcclusionPairIndex(i, j);
        if (idx < outOcclusion.size()) {
            outOcclusion[idx] = 0.0f;
        }
        return;
    }

    const std::size_t pairIdx = BakedOcclusionPairIndex(i, j);
    const float visVal = (pairIdx < m_VisibilityMatrix.size()) ? m_VisibilityMatrix[pairIdx] : 0.0f;
    if (visVal == 0.0f) {
        const float rawVal = (pairIdx < m_RawOcclusion.size()) ? m_RawOcclusion[pairIdx] : 0.0f;
        if (pairIdx < outOcclusion.size()) {
            outOcclusion[pairIdx] = rawVal;
        }
        return;
    }

    if (filterMode != 1) {
        return;
    }

    float sum = 0.0f;
    float weightCount = 0.0f;
    for (int neighbor : visJ) {
        if (neighbor != i) {
            const std::size_t idx = BakedOcclusionPairIndex(neighbor, i);
            if (idx < m_RawOcclusion.size()) {
                sum += m_RawOcclusion[idx];
                weightCount += 1.0f;
            }
        }
    }
    for (int neighbor : visI) {
        if (neighbor != j) {
            const std::size_t idx = BakedOcclusionPairIndex(neighbor, j);
            if (idx < m_RawOcclusion.size()) {
                sum += m_RawOcclusion[idx];
                weightCount += 1.0f;
            }
        }
    }

    if (pairIdx < outOcclusion.size() && weightCount > 0.0f) {
        outOcclusion[pairIdx] = sum / weightCount;
    }
}

// Reconstructed from steamaudio.dll @ 0x180078530 (CSteamAudioBakedOcclusionData::SpatialFilter)
void CSteamAudioBakedOcclusionData::SpatialFilter(
    int filterMode,
    float filterScale,
    float gridSpacing) {
    if (filterMode == 0) {
        m_FilteredOcclusion = m_RawOcclusion;
        return;
    }

    const int probeCount = static_cast<int>(m_ProbePositions.size());
    m_FilteredOcclusion.assign(m_RawOcclusion.size(), 0.0f);

    const float searchRadius = std::max(kSteamAudioMinProbeRadius, filterScale * gridSpacing);
    const float radiusSq = searchRadius * searchRadius;

    std::vector<std::vector<int>> visibleNeighbors(static_cast<std::size_t>(probeCount));
    for (int i = 0; i < probeCount; ++i) {
        const ProbeVec3_t& pi = m_ProbePositions[static_cast<std::size_t>(i)];
        for (int n = 0; n < probeCount; ++n) {
            const ProbeVec3_t& pn = m_ProbePositions[static_cast<std::size_t>(n)];
            const float dx = pi.x - pn.x;
            const float dy = pi.y - pn.y;
            const float dz = pi.z - pn.z;
            if (dx * dx + dy * dy + dz * dz <= radiusSq) {
                const std::size_t idx = BakedOcclusionPairIndex(i, n);
                const float vis = (i == n) ? 0.0f
                    : ((idx < m_VisibilityMatrix.size()) ? m_VisibilityMatrix[idx] : 1.0f);
                if (vis <= 0.0f) {
                    visibleNeighbors[static_cast<std::size_t>(i)].push_back(n);
                }
            }
        }
    }

    for (int i = 0; i < probeCount; ++i) {
        for (int j = i + 1; j < probeCount; ++j) {
            FilterProbePair(
                i,
                visibleNeighbors[static_cast<std::size_t>(i)],
                j,
                visibleNeighbors[static_cast<std::size_t>(j)],
                filterMode,
                m_FilteredOcclusion);
        }
    }
}

} // namespace cs2::soundsystem
